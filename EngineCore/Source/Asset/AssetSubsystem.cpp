#include "SimpleEngine/Asset/AssetSubsystem.h"

#include "SimpleEngine/App/Application.h"
#include "SimpleEngine/Asset/AssetMetadata.h"
#include "SimpleEngine/Asset/AssetPool.h"
#include "SimpleEngine/Asset/AssetRegistry.h"
#include "SimpleEngine/Asset/BuiltinAssets.h"
#include "SimpleEngine/Asset/DerivedDataCache.h"
#include "SimpleEngine/Core/Concurrency/AsyncFileIO.h"
#include "SimpleEngine/Core/Concurrency/Coroutine/CoroutinePrimitives.h"
#include "SimpleEngine/Core/FileSystem/VFS.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Reflection/TypeRecordRegistry.h"
#include "SimpleEngine/Core/Reflection/TypeRegistry.h"
#include "SimpleEngine/Core/Reflection/ValueOpsRegistry.h"
#include "SimpleEngine/Core/Serialization/BinaryArchive.h"
#include "SimpleEngine/Core/Serialization/SerializePlanRegistry.h"
#include "SimpleEngine/Core/Serialization/Serializer.h"
#include "SimpleEngine/Core/Subsystem/FrameScheduler.h"
#include "SimpleEngine/Core/Subsystem/SubsystemRegistration.h"
#include "SimpleEngine/Core/Time/FrameClock.h"
#include "SimpleEngine/Utility/Debug.h"


namespace se
{
SE_REGISTER_SUBSYSTEM(AssetSubsystem);

AssetSubsystem::AssetSubsystem() = default;
AssetSubsystem::~AssetSubsystem() = default;

bool AssetSubsystem::Initialize()
{
    ConsoleLog(ELogLevel::Info, "Initializing Asset subsystem...");

    // Create AssetPool Instance
    pool = std::make_unique<AssetPool>(GetApplication().GetFrameClock());

    // Create Asset Registry Instance
    registry = std::make_unique<AssetRegistry>();

    // Create DerivedDataCache Instance
    const VPath ddc_vpath = "Cache://DDC";
    const Path ddc_path = VFS::ToPath(ddc_vpath);
    if (ddc_path.IsEmpty())
    {
        ConsoleLog(ELogLevel::Error, "Failed to resolve DDC path: {}", ddc_vpath);
        return false;
    }
    ddc = std::make_unique<DerivedDataCache>(ddc_path);

    // Built-In 에셋 등록 (DefaultLit, DefaultLitInstance, White1x1)
    SeedBuiltinAssets(*this);

    return true;
}

void AssetSubsystem::Release()
{
    ConsoleLog(ELogLevel::Info, "Releasing Asset subsystem...");

    ddc.reset();
    registry.reset();
    pool.reset();
}

void AssetSubsystem::RegisterFrameSchedule(FrameScheduler& scheduler)
{
    scheduler.Add(EFramePhase::FrameEnd, [this] { EndFrame(); });
}

void AssetSubsystem::SetDDCMissHandler(DDCMissHandler handler)
{
    ddc_miss_handler = std::move(handler);
}

void AssetSubsystem::DeferRelease(AssetPayload payload)
{
    if (!payload.ptr)
    {
        return;
    }

    if (!SE_ENSURE(payload.destructor))
    {
        ConsoleLog(ELogLevel::Error, "AssetSubsystem::DeferRelease - Destructor is null for a valid asset pointer! Memory leak occurred.");
        return;
    }

    pool->DeferDestroy(std::move(payload), GetApplication().GetFrameClock().GetFrameIndex());
}

void AssetSubsystem::EndFrame()
{
    ZoneScopedN("AssetSubsystem::EndFrame");

    const u64 current_frame = GetApplication().GetFrameClock().GetFrameIndex();
    pool->ProcessPendingDestroy(current_frame);
    pool->EvictIfOverBudget(current_frame);
}

namespace
{
/** 로그에 쓸 타입 이름을 돌려줍니다. 등록되지 않은 타입이면 빈 문자열입니다. */
[[nodiscard]] StringView RegisteredNameOf(TypeId type_id)
{
    if (const auto info = TypeRegistry::Get().Find(type_id))
    {
        return info->name;
    }
    return {};
}

/** 에셋 타입의 SerializePlan을 찾습니다. */
[[nodiscard]] Expected<const SerializePlan*, String> FindPayloadPlan(TypeId type_id)
{
    if (!TypeRegistry::Get().Find(type_id).HasValue())
    {
        return Unexpected{ String::Format("type {:#x} is not registered with SE_REFLECT_BEGIN", type_id.Value()) };
    }
    return SerializePlanRegistry::Get().FindOrCompile(type_id);
}
} // namespace

Array<u8> AssetSubsystem::SerializeAssetPayload(const AssetBase& asset)
{
    const TypeRecord& record = *asset.GetTypeRecord();
    const auto plan = FindPayloadPlan(record.id);
    if (plan.HasError())
    {
        ConsoleLog(ELogLevel::Warning, "Cannot serialize asset type {}: {}", record.name, plan.Error());
        return {};
    }
    const SerializePlan& payload_plan = *plan.Value();

    // 필드 오프셋은 가장 파생된 타입 기준이므로, AssetBase 서브오브젝트가 아닌 완전 객체의 주소를 넘김
    const void* complete = CompleteObjectOf(&asset);
    if (complete == nullptr)
    {
        ConsoleLog(ELogLevel::Warning, "Cannot serialize asset type {}: AssetBase is not a single SE_BASE of the registered type", record.name);
        return {};
    }

    Array<u8> payload;
    BinaryFileWriter writer(payload, payload_plan.type, payload_plan.SchemaHash());
    const auto result = serde::Serialize(writer, payload_plan, complete);
    writer.Finish();
    if (result.HasError())
    {
        ConsoleLog(
            ELogLevel::Warning, "Failed to serialize asset payload ({}): {} (path: '{}')",
            record.name, result.Error().message, result.Error().path
        );
        return {};
    }
    return payload;
}

AssetPayload AssetSubsystem::DeserializeAssetPayload(TypeId type_id, ArrayView<const u8> payload_view)
{
    const StringView type_name = RegisteredNameOf(type_id);
    const auto ops = ValueOpsRegistry::Get().Find(type_id);
    const auto record = TypeRecordRegistry::Get().Find(type_id);
    if (!ops || !ops->new_object || !ops->delete_object || !record || !IsA<AssetBase>(type_id))
    {
        ConsoleLog(ELogLevel::Warning, "Cannot deserialize asset type: {}", type_name);
        return {};
    }

    const auto plan = FindPayloadPlan(type_id);
    if (plan.HasError())
    {
        ConsoleLog(ELogLevel::Warning, "Cannot deserialize asset type {}: {}", type_name, plan.Error());
        return {};
    }
    const SerializePlan& payload_plan = *plan.Value();

    // 루트 타입, 스키마 해시, 체크섬이 맞지 않으면 객체를 만들기 전에 거절하므로, 바뀐 타입으로 쓴 옛 payload를 잘못 읽지 않음
    BinaryFileReader reader(payload_view, payload_plan.type, payload_plan.SchemaHash());
    if (reader.HasError())
    {
        ConsoleLog(ELogLevel::Warning, "Rejected asset payload ({}): {}", type_name, reader.GetError());
        return {};
    }

    void* raw = ops->new_object();
    if (!raw)
    {
        return {};
    }

    if (const auto result = serde::Deserialize(reader, payload_plan, raw); result.HasError())
    {
        ConsoleLog(
            ELogLevel::Warning, "Failed to deserialize asset payload ({}): {} (path: '{}')",
            type_name, result.Error().message, result.Error().path
        );
        ops->delete_object(raw);
        return {};
    }

    // AssetPayload::destructor는 ptr을 받으므로, AssetBase 서브오브젝트가 완전 객체와 같은 주소여야 함
    AssetBase* asset = static_cast<AssetBase*>(CastById(raw, type_id, TypeId::Of<AssetBase>(), *record));
    SE_ASSERT(asset == raw, "AssetBase of '{}' must be at offset 0.", type_name);
    return {
        .ptr = asset,
        .destructor = ops->delete_object,
    };
}

HandleData AssetSubsystem::LoadInternal(TypeId expected_type, const AssetPath& source_path, EScopeLayer scope)
{
    ZoneScopedN("AssetSubsystem::LoadInternal");
    SE_DEBUG_EXPRESSION({
        const String zone_text = String::Format("{} | {}", RegisteredNameOf(expected_type), source_path.ToString());
        ZoneText(zone_text.CStr(), zone_text.ByteLen());
    })

    const VPath& file_vpath = source_path.GetFilePath();
    const bool has_sub_name = source_path.HasSubAsset();

    // Registry에서 AssetId 조회
    auto find_asset_id = [&] -> Optional<AssetId>
    {
        if (has_sub_name)
        {
            // Case A: sub_name 있음 -> 정확히 매칭
            return registry->GetAssetId(source_path);
        }

        // Case B: sub_name 없음 -> 해당 타입의 첫 번째 Asset
        return registry->FindFirstOfType(file_vpath, expected_type);
    };

    HandleData handle_data;
    HandleTable& table = pool->GetTable();

    // Dangling Reference 방지를 위해, 매번 직접 인덱스로 접근
    const auto get_slot = [&] -> SlotEntry&
    {
        return table.GetSlot(handle_data.index);
    };

    for (usize attempt = 0; attempt < 2; ++attempt)
    {
        bool ddc_missing_or_corrupted = false;

        // 이미 등록된 Asset인지 확인
        if (const auto asset_id = find_asset_id())
        {
            const AssetId& current_id = *asset_id;
            handle_data = pool->FindOrCreate(current_id, expected_type, source_path);

            // [Slot-Level Lock] 로딩 상태 동기화
            switch (AcquireLoadSlot(handle_data, expected_type))
            {
            case ESlotAcquireResult::Loaded:
                return handle_data;
            case ESlotAcquireResult::Failed:
                return {};
            case ESlotAcquireResult::Acquired:
                break;
            default:
                SE_UNREACHABLE();
            }

            // DDC Hit 검사 및 로드 수행
            ContentHash source_hash;
            u32 cache_version;
            const bool has_meta = registry->ReadRecord(current_id, [&source_hash, &cache_version](const AssetRecord& record)
            {
                source_hash = record.metadata.source_hash;
                cache_version = record.metadata.cache_version;
            });

            if (has_meta && ddc->IsValid(current_id.GetGuid(), source_hash, cache_version))
            {
                if (auto entry_opt = ddc->Load(current_id.GetGuid()))
                {
                    if (AssetPayload payload = DeserializeAssetPayload(expected_type, entry_opt->payload))
                    {
                        CommitLoadedPayload(handle_data, std::move(payload), entry_opt->payload.Len(), scope);
                        ConsoleLog(ELogLevel::Debug, "Loaded from DDC: {}", source_path.ToString());
                        return handle_data;
                    }
                }
            }

            // 여기까지 왔다면 DDC가 없거나 손상된 것.
            ConsoleLog(ELogLevel::Warning, "DDC entry missing or corrupted for: {}", source_path.ToString());
            ddc_missing_or_corrupted = true;
        }

        /* Import 여부 결정
         *  - 파일 자체가 한 번도 Import 안 된 새 파일이거나 (!IsFileImported)
         *  - 파일은 Import 되었는데 DDC가 날아갔을 때만 (ddc_missing_or_corrupted) Import 수행
         *  (※ 파일이 Import 되었는데 id_opt가 없는 경우는 '없는 에셋(오타 등)'을 찾은 것이므로 건너뜀)
         */
        if (!registry->IsFileImported(file_vpath) || ddc_missing_or_corrupted)
        {
            std::unique_lock lock(loading_mutex);

            // 다른 스레드에서 이미 이 파일을 Import 중이라면 대기
            import_cv.wait(lock, [&] { return !files_currently_importing.Contains(file_vpath); });

            // double-check
            if (handle_data.IsValid() && get_slot().GetState() == ELoadingState::Loaded)
            {
                return handle_data;
            }

            // 아직 Import 안 됨 -> 현재 스레드에서 Import 권한을 획득함
            if (ddc_miss_handler)
            {
                files_currently_importing.Insert(file_vpath);
                lock.unlock(); // 무거운 Import 도중 락 해제

                ConsoleLog(ELogLevel::Info, "Triggering DDC Miss Handler for: {}", file_vpath.ToString());
                const bool import_success = ddc_miss_handler(*this, file_vpath);

                // Import 완료 (성공/실패 무관)
                lock.lock();
                files_currently_importing.Remove(file_vpath);
                import_cv.notify_all(); // 대기 중이던 다른 스레드들을 깨움

                if (import_success)
                {
                    // 성공했다면, 내가 쥐고 있던 Slot의 상태를 Unloaded로 초기화
                    // 그리고 continue 후, 위에서 다시 BeginLoad()를 획득하고 DDC를 읽도록 함.
                    if (handle_data.IsValid())
                    {
                        get_slot().SetState(ELoadingState::Unloaded);
                    }
                    continue;
                }
            }
            else
            {
                ConsoleLog(ELogLevel::Error, "DDC Miss in Runtime mode. Asset not cooked.");
            }
        }

        // 임포트를 할 수 없거나, 임포트에 실패했으면 더 시도할 필요 없이 루프 탈출
        break;
    }

    // 실패 처리
    if (handle_data.IsValid())
    {
        get_slot().SetState(ELoadingState::Failed);
    }

    if (has_sub_name)
    {
        ConsoleLog(ELogLevel::Error, "Sub-asset not found: {}", source_path.ToString());
    }
    else
    {
        ConsoleLog(ELogLevel::Error, "No asset of type '{}' found in file: {}", RegisteredNameOf(expected_type), file_vpath);
    }
    return {};
}

// ReSharper disable once CppMemberFunctionMayBeConst
AssetSubsystem::ESlotAcquireResult AssetSubsystem::AcquireLoadSlot(HandleData handle_data, TypeId expected_type)
{
    HandleTable& table = pool->GetTable();
    while (true)
    {
        SlotEntry& slot = table.GetSlot(handle_data.index);
        const ELoadingState state = slot.GetState();

        if (state == ELoadingState::Loaded)
        {
            if (slot.asset_type == expected_type)
            {
                return ESlotAcquireResult::Loaded;
            }
            ConsoleLog(ELogLevel::Error, "Asset Type Mismatch!");
            return ESlotAcquireResult::Failed;
        }

        if (state == ELoadingState::Loading)
        {
            // TODO: WaitForLoadComplete는 블로킹 함수라서,
            //       만약 병목이 될 경우 co_await 기반의 비동기 대기(SlotEntry에 awaitable notify)로 교체하여
            //       워커 스레드를 양보할 수 있도록 개선.
            slot.WaitForLoadComplete();
            continue;
        }

        if (slot.BeginLoad())
        {
            return ESlotAcquireResult::Acquired;
        }
    }
}

void AssetSubsystem::CommitLoadedPayload(HandleData handle_data, AssetPayload payload, u64 payload_size, EScopeLayer scope)
{
    HandleTable& table = pool->GetTable();
    SlotEntry& current_slot = table.GetSlot(handle_data.index);

    AssetPayload old_payload = current_slot.ExchangePayload(std::move(payload));

    const u64 old_size = current_slot.asset_size_bytes;
    const u64 new_size = payload_size;
    current_slot.asset_size_bytes = new_size;
    current_slot.last_access_frame.store(GetApplication().GetFrameClock().GetFrameIndex(), std::memory_order_relaxed);
    current_slot.scope = scope;

    if (new_size > old_size)
    {
        table.TrackMemoryUsage(new_size - old_size);
    }
    else if (new_size < old_size)
    {
        table.UntrackMemoryUsage(old_size - new_size);
    }

    current_slot.SetState(ELoadingState::Loaded);

    if (old_payload)
    {
        DeferRelease(std::move(old_payload));
    }
}

HandleData AssetSubsystem::RegisterBuiltinInternal(const AssetId& asset_id, TypeId type_id, AssetPayload payload, u64 asset_size)
{
    const HandleData handle_data = pool->FindOrCreate(asset_id, type_id, {});
    SlotEntry& slot = pool->GetTable().GetSlot(handle_data.index);

    if (!slot.BeginLoad())
    {
        if (slot.GetState() == ELoadingState::Loaded)
        {
            return handle_data;
        }
        ConsoleLog(ELogLevel::Warning, "RegisterBuiltinInternal: Slot is not in a loadable state for asset.");
        return {};
    }

    CommitLoadedPayload(handle_data, std::move(payload), asset_size, EScopeLayer::Global);
    return handle_data;
}

HandleData AssetSubsystem::FindInternal(TypeId expected_type, const AssetId& asset_id) const
{
    Optional<HandleData> handle_opt = pool->Find(asset_id);
    if (!handle_opt.HasValue())
    {
        return {};
    }

    const HandleData& handle_data = handle_opt.Value();
    const SlotEntry& slot = pool->GetTable().GetSlot(handle_data.index);

    if (slot.asset_type != expected_type)
    {
        ConsoleLog(
            ELogLevel::Error, "Asset Type Mismatch! Requested: {}, Found: {}",
            RegisteredNameOf(expected_type), RegisteredNameOf(slot.asset_type)
        );
        return {};
    }

    return handle_data;
}

JobTask<HandleData> AssetSubsystem::LoadAsyncInternal(TypeId expected_type, AssetPath source_path, EScopeLayer scope)
{
    // Worker 스레드로 전환 (호출 스레드 비블로킹 보장)
    co_await ResumeOn{ EJobThread::Worker };

    ZoneScopedN("AssetSubsystem::LoadAsyncInternal");
    SE_DEBUG_EXPRESSION({
        const String zone_text = String::Format("{} | {}", RegisteredNameOf(expected_type), source_path.ToString());
        ZoneText(zone_text.CStr(), zone_text.ByteLen());
    })

    const VPath& file_vpath = source_path.GetFilePath();
    const bool has_sub_name = source_path.HasSubAsset();

    // Registry에서 AssetId 조회
    auto find_asset_id = [&] -> Optional<AssetId>
    {
        if (has_sub_name)
        {
            return registry->GetAssetId(source_path);
        }
        return registry->FindFirstOfType(file_vpath, expected_type);
    };

    const auto id_opt = find_asset_id();
    if (!id_opt)
    {
        // Registry에 없으면 동기 fallback (DDC miss handler가 Import를 수행할 수 있음)
        co_return LoadInternal(expected_type, source_path, scope);
    }

    const AssetId& asset_id = id_opt.Value();
    HandleData handle_data = pool->FindOrCreate(asset_id, expected_type, source_path);

    // 메모리 캐시 hit 또는 다른 스레드가 로딩 중이면 대기
    switch (AcquireLoadSlot(handle_data, expected_type))
    {
    case ESlotAcquireResult::Loaded:
        co_return handle_data;
    case ESlotAcquireResult::Failed:
        co_return HandleData{};
    case ESlotAcquireResult::Acquired:
        break;
    default:
        SE_UNREACHABLE();
    }

    // DDC validity 확인
    ContentHash source_hash;
    u32 cache_version;
    const bool has_meta = registry->ReadRecord(asset_id, [&source_hash, &cache_version](const AssetRecord& record)
    {
        source_hash = record.metadata.source_hash;
        cache_version = record.metadata.cache_version;
    });

    if (has_meta && ddc->IsValid(asset_id.GetGuid(), source_hash, cache_version))
    {
        // 비동기 I/O로 DDC 캐시 파일 읽기
        const Path cache_path = ddc->BuildCachePath(asset_id.GetGuid());

        if (AsyncFileIO::IsInitialized())
        {
            if (const IOResult io_result = co_await AsyncFileIO::Get().ReadFileAsync(cache_path))
            {
                if (const auto cache_entry = DerivedDataCache::ParseFromBuffer(io_result.AsView()))
                {
                    if (AssetPayload payload = DeserializeAssetPayload(expected_type, cache_entry->payload))
                    {
                        CommitLoadedPayload(handle_data, std::move(payload), cache_entry->payload.Len(), scope);
                        ConsoleLog(ELogLevel::Debug, "LoadAsync: Loaded from DDC (async I/O): {}", source_path.ToString());
                        co_return handle_data;
                    }
                }
            }
        }
    }

    // DDC miss 또는 비동기 I/O 실패 -> 동기 fallback
    // BeginLoad 상태를 되돌려서 LoadInternal이 다시 획득할 수 있게 함
    pool->GetTable().GetSlot(handle_data.index).SetState(ELoadingState::Unloaded);

    ConsoleLog(ELogLevel::Debug, "LoadAsync: Falling back to sync LoadInternal: {}", source_path.ToString());
    co_return LoadInternal(expected_type, source_path, scope);
}

HandleTable& AssetSubsystem::GetHandleTable() const
{
    return pool->GetTable();
}
} // namespace se


SE_REFLECT_BEGIN(se::AssetSubsystem)
    SE_BASE(se::SubsystemBase)
    SE_FIELD(pool)
    SE_FIELD(registry)
    SE_FIELD(ddc)
    SE_FIELD(ddc_miss_handler)
    SE_FIELD(loading_mutex)
    SE_FIELD(import_cv)
    SE_FIELD(files_currently_importing)
SE_REFLECT_END()
