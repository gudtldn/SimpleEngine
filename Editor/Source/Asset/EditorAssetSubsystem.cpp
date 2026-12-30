// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "Asset/EditorAssetSubsystem.h"

#include "SimpleEditor/Asset/MetaFileContent.h"
#include "SimpleEditor/Asset/AssetMeta.h"
#include "SimpleEditor/Asset/ImportSettings/MeshImportSettings.h"
#include "SimpleEditor/Asset/Pipeline/AssetImporter.h"
#include "SimpleEditor/Asset/Pipeline/PipelineProcessorStack.h"
#include "SimpleEditor/Asset/Pipeline/Factories/MaterialInstanceFactory.h"
#include "SimpleEditor/Asset/Pipeline/Factories/StaticMeshFactory.h"
#include "SimpleEditor/Asset/Pipeline/Factories/Texture2DFactory.h"
#include "SimpleEditor/Asset/Pipeline/Translators/AssimpTranslator.h"
#include "SimpleEditor/UI/PropertyDrawer/PropertyDrawer.h"

#include "SimpleEngine/Asset/AssetMetadata.h"
#include "SimpleEngine/Asset/AssetRegistry.h"
#include "SimpleEngine/Asset/AssetSubsystem.h"
#include "SimpleEngine/Asset/DerivedDataCache.h"
#include "SimpleEngine/Core/Concurrency/JobSystem.h"
#include "SimpleEngine/Core/Container/FixedArray.h"
#include "SimpleEngine/Core/Container/HashSet.h"
#include "SimpleEngine/Core/FileSystem/FileSystem.h"
#include "SimpleEngine/Core/FileSystem/VFS.h"
#include "SimpleEngine/App/ApplicationEvents.h"
#include "SimpleEngine/Core/Engine/Engine.h"
#include "SimpleEngine/Core/Input/InputSubsystem.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Reflection/TypeRecordRegistry.h"
#include "SimpleEngine/Core/Reflection/TypeRegistry.h"
#include "SimpleEngine/Core/Reflection/ValueOpsRegistry.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemRegistration.h"
#include "SimpleEngine/Graphics/RenderSubsystem.h"
#include "SimpleEngine/Utility/ScopedTimer.h"
#include "SimpleEngine/Utility/SHA256.h"
#include "SimpleEngine/Utility/SubsystemUtils.h"

#include "tracy/Tracy.hpp"

#include <algorithm>


namespace se::editor
{
namespace
{
/** 에셋을 스캔할 VFS 스킴 목록입니다. */
constexpr FixedArray<StringView, 2> SCAN_SCHEMES = { "CoreAssets", "EditorAssets" };

/** D&D Import 후 백그라운드 Cook을 위한 코루틴 함수 */
JobTask<void> MakeImportCookTask(EditorAssetSubsystem& self, VPath vpath)
{
    const ScopedTimer timer;
    const bool success = self.CookAsset(vpath);

    if (success)
    {
        ConsoleLog(ELogLevel::Info, "ImportExternalFile: Cook complete {} ({:.1f}ms)", vpath, timer.ElapsedMs());
    }
    else
    {
        ConsoleLog(ELogLevel::Error, "ImportExternalFile: Cook failed for: {}", vpath);
    }
    co_return;
}

/** ScanWorkspace에서 Dirty 파일을 병렬로 Cook하기 위한 코루틴 함수 */
JobTask<void> MakeCookTask(EditorAssetSubsystem& self, VPath vpath, std::atomic<usize>& completed, usize total)
{
    const ScopedTimer timer;
    const bool success = self.CookAsset(vpath);
    const usize n = completed.fetch_add(1, std::memory_order_relaxed) + 1;

    if (success)
    {
        ConsoleLog(ELogLevel::Info, "Cooked [{}/{}] {} ({:.1f}ms)", n, total, vpath, timer.ElapsedMs());
    }
    else
    {
        ConsoleLog(ELogLevel::Warning, "Cook failed [{}/{}] {} ({:.1f}ms)", n, total, vpath, timer.ElapsedMs());
    }
    co_return;
}
} // namespace


SE_REGISTER_LEGACY_SUBSYSTEM(EditorAssetSubsystem)
    .DependsOn<se::AssetSubsystem>()
    .DependsOn<se::RenderSubsystem>()
    .DependsOn<se::InputSubsystem>()
    .UpdateDependsOn<se::InputSubsystem>();


EditorAssetSubsystem::EditorAssetSubsystem() = default;
EditorAssetSubsystem::~EditorAssetSubsystem() = default;

bool EditorAssetSubsystem::Initialize()
{
    asset_subsystem = &GetSubsystemChecked<AssetSubsystem>();
    input_subsystem = &GetSubsystemChecked<InputSubsystem>();
    file_watcher.Start();
    shader_recompiler.Initialize(asset_subsystem->GetDDC(), GetSubsystemChecked<RenderSubsystem>());

    {
        // Create AssetImporter Instance
        importer = std::make_unique<AssetImporter>();

        // Register Translators
        importer->RegisterTranslator<AssimpTranslator>();

        // Register Factories
        importer->RegisterFactory<Texture2DFactory>();
        importer->RegisterFactory<MaterialInstanceFactory>(*asset_subsystem);
        importer->RegisterFactory<StaticMeshFactory>();
    }

    // Translator별 기본 ImportProfile 프리셋 등록
    preset_manager.RegisterPreset<AssimpTranslator>([](ImportProfile& profile)
    {
        profile.Emplace<MeshImportSettings>();
    });

    asset_subsystem->SetDDCMissHandler([this](AssetSubsystem&, const VPath& file_vpath) -> bool
    {
        return CookAsset(file_vpath);
    });

    // Registry 스냅샷 복원 시도 (성공 시 Hot Start, 실패 시 Cold Start)
    const bool is_hot_start = LoadRegistrySnapshot();

    // SCAN_SCHEMES에 마운트된 디렉토리를 스캔
    // found_vpaths를 모든 스캔에 공유하여 스킴간 고아 오탐 방지
    HashSet<VPath> all_found_vpaths;
    VFS::Get().VisitMounts([&](StringView scheme, const Path& physical_path, i32)
    {
        if (std::ranges::find(SCAN_SCHEMES, scheme) == SCAN_SCHEMES.end())
        {
            return;
        }

        ScanWorkspace(physical_path, all_found_vpaths);
    });

    // === 삭제된 파일 감지 (Hot Start 전용) ===
    if (is_hot_start)
    {
        AssetRegistry& registry = asset_subsystem->GetRegistry();

        Array<VPath> orphaned;
        registry.VisitAllPaths([&all_found_vpaths, &orphaned](const VPath& registered_vpath)
        {
            if (!all_found_vpaths.Contains(registered_vpath))
            {
                orphaned.Push(registered_vpath);
            }
        });

        u32 orphaned_count = 0;
        for (const VPath& vpath : orphaned)
        {
            ConsoleLog(ELogLevel::Warning, "Asset file deleted (offline): {}", vpath);

            // DependencyGraph에서 AssetID 제거
            for (const AssetId& id : registry.GetAssetsInFile(vpath))
            {
                dep_graph.RemoveNode(id);
            }

            registry.UnregisterByPath(vpath);

            // 고아 .meta 정리
            if (const Path physical = VFS::ToPath(vpath); !physical.IsEmpty())
            {
                asset_meta::Delete(physical);
            }
            ++orphaned_count;
        }

        if (orphaned_count > 0)
        {
            ConsoleLog(ELogLevel::Info, "Hot Start: removed {} orphaned assets", orphaned_count);
        }
    }

    // === AssetDependencyGraph 초기 구축 ===
    BuildDependencyGraph();

    // OS 파일 드롭 이벤트 구독
    if (ApplicationEvents* events = Engine::Get().GetApplicationEvents())
    {
        file_drop_handle = events->on_file_dropped.Add([this](const Path& file_path)
        {
            ImportExternalFile(file_path);
        });
    }
    else
    {
        ConsoleLog(ELogLevel::Warning, "EditorAssetSubsystem: ApplicationEvents is not set, file drop events are not subscribed");
    }

    // PropertyPanel D&D용 AssetDropResolver 등록
    DrawerRegistry::Get().SetAssetDropResolver([this](const char* dropped_path) -> AssetId
    {
        // dropped_path는 AssetsBrowserPanel에서 전달한 물리 경로
        // VFS 역변환 -> Registry에서 첫 번째 에셋 ID 조회
        const auto file_vpath_opt = VFS::Unresolve(Path{ dropped_path });
        if (!file_vpath_opt)
        {
            return {};
        }

        const AssetRegistry& registry = asset_subsystem->GetRegistry();
        const Array<AssetId> assets = registry.GetAssetsInFile(*file_vpath_opt);
        if (assets.IsEmpty())
        {
            return {};
        }
        return assets.Front().Value();
    });

    return true;
}

void EditorAssetSubsystem::Release()
{
    // 에디터 종료 시 Registry 스냅샷 저장
    SaveRegistrySnapshot();

    // 이벤트 구독 해제
    file_drop_handle.Reset();

    // AssetDropResolver 해제
    DrawerRegistry::Get().SetAssetDropResolver(nullptr);

    if (asset_subsystem)
    {
        asset_subsystem->SetDDCMissHandler(nullptr);
    }
    importer.reset();
    shader_recompiler.Release();
    input_subsystem = nullptr;
}

void EditorAssetSubsystem::Update(f64 /*delta_time*/)
{
    shader_recompiler.Update(*input_subsystem);
}

void EditorAssetSubsystem::ScanWorkspace(const Path& root_path, HashSet<VPath>& inout_found_vpaths)
{
    ZoneScopedN("EditorAssetSubsystem::ScanWorkspace");

    if (!root_path.Exists() || !root_path.IsDirectory())
    {
        ConsoleLog(ELogLevel::Warning, "ScanWorkspace: Invalid directory: {}", root_path);
        return;
    }

    // === 디렉토리 순회, 파일 분류 ===
    struct OrphanMeta
    {
        Path source_path; // 빈 경로면 소비됨(이동 매칭 완료) 표시
        MetaFileContent content;
    };

    Array<Path> source_files;
    Array<OrphanMeta> orphan_metas;

    {
        Array<Path> stack;
        stack.Push(root_path);

        while (const auto dir = stack.Pop())
        {
            for (const DirectoryEntry& entry : fs::ReadDir(*dir))
            {
                const Path& entry_path = entry.GetPath();

                // 디렉토리는 재귀적으로 스캔
                if (entry.IsDirectory())
                {
                    stack.Push(entry_path);
                    continue;
                }

                // 일반 파일이 아닌 경우 스킵
                if (!entry.IsFile())
                {
                    continue;
                }

                // 실제 Source 파일도 같이 존재하는지 확인
                const auto ext_opt = entry_path.Extension();
                if (ext_opt == ".meta")
                {
                    // .meta 파일의 소스 파일 존재 여부 확인 -> 없으면 고아 .meta
                    Path source = asset_meta::SourcePathOf(entry_path);
                    if (!source.Exists())
                    {
                        if (auto content = asset_meta::Load(source))
                        {
                            orphan_metas.Push({
                                .source_path = std::move(source),
                                .content = std::move(content).Value(),
                            });
                        }
                    }
                    continue;
                }

                // Import 불가능한 파일은 스킵
                if (!importer->CanImport(entry_path))
                {
                    continue;
                }

                source_files.Push(entry_path);
                if (auto vpath = VFS::Unresolve(entry_path))
                {
                    inout_found_vpaths.Insert(std::move(vpath).Value());
                }
                else
                {
                    ConsoleLog(ELogLevel::Warning, "ScanWorkspace: File is outside VFS bounds: {}", entry_path);
                }
            }
        }
    }

    // === 고아 .meta 해시 인덱스 구축 (이동 감지용) ===
    HashMap<ContentHash, u32> orphan_by_hash;
    for (const auto [n, orphan_meta] : orphan_metas | std::views::enumerate)
    {
        const ContentHash& hash = orphan_meta.content.metadata.source_hash;
        if (!hash.IsZero())
        {
            orphan_by_hash.Insert(hash, static_cast<u32>(n));
        }
    }

    // === 소스 파일별 처리 ===
    u32 new_count = 0;
    u32 dirty_count = 0;
    u32 clean_count = 0;
    u32 moved_count = 0;

    // Background Cook 목록
    Array<VPath> dirty_vpaths;

    for (const Path& file_path : source_files)
    {
        Optional<MetaFileContent> content_opt;

        if (asset_meta::Exists(file_path))
        {
            // 기존 .meta 로드
            content_opt = asset_meta::Load(file_path);
        }
        else if (!orphan_by_hash.IsEmpty())
        {
            // .meta 없음 -> 해시 매칭으로 오프라인 이동 감지
            const ContentHash hash = sha256::HashFile(file_path);
            if (const auto idx = orphan_by_hash.Find(hash))
            {
                OrphanMeta& orphan = orphan_metas[*idx];

                ConsoleLog(ELogLevel::Info, "Asset moved (offline): {} -> {}", orphan.source_path, file_path);

                // 고아 .meta의 GUID를 계승하여 새 위치에 저장
                MetaFileContent adopted = std::move(orphan.content);
                adopted.metadata.source_mtime = fs::LastWriteTime(file_path).ValueOrDefault();
                adopted.metadata.source_size = static_cast<u64>(fs::FileSize(file_path).ValueOrDefault());

                asset_meta::Save(file_path, adopted);
                asset_meta::Delete(orphan.source_path);

                orphan.source_path = {}; // 소비됨 표시
                orphan_by_hash.Remove(hash);
                ++moved_count;

                content_opt = std::move(adopted);
            }
        }

        // 새로운 파일인 경우, .meta 파일 생성
        if (!content_opt.HasValue())
        {
            content_opt = EnsureMetaFile(file_path); // TODO: 새 파일이 많을 때 여기서 병목이 생김 (Blocking)

            // EnsureMetaFile이 실패한 경우 (로그는 내부에서 남김)
            if (!content_opt.HasValue())
            {
                continue;
            }
        }

        // VPath 변환 (Registry 등록 + cook dispatch 모두에 필요)
        auto file_vpath_opt = VFS::Unresolve(file_path);
        if (!file_vpath_opt)
        {
            ConsoleLog(ELogLevel::Error, "ScanWorkspace: Fatal error, lost VFS tracking for: {}", file_path);
            continue;
        }

        const AssetMetadata& meta = content_opt->metadata;
        const bool is_new = meta.sub_assets.IsEmpty();
        const bool is_dirty = !is_new && IsAssetDirty(file_path, *content_opt);

        if (is_new || is_dirty)
        {
            // Background Cook 목록에 Push
            dirty_vpaths.Push(std::move(file_vpath_opt).Value());
            if (is_new)
            {
                ++new_count;
            }
            if (is_dirty)
            {
                ++dirty_count;
            }
        }
        else
        {
            ++clean_count;
        }

        RegisterFromMeta(*file_vpath_opt, meta);
    }

    // 백그라운드 병렬 Cook
    if (!dirty_vpaths.IsEmpty())
    {
        const usize total_tasks = dirty_vpaths.Len();
        std::atomic<usize> completed = 0;

        ConsoleLog(ELogLevel::Info, "Dispatching {} background cook tasks", total_tasks);

        Array<JobHandle<void>> cook_handles;
        cook_handles.Reserve(total_tasks);

        for (const VPath& vpath : dirty_vpaths)
        {
            cook_handles.Push(JobSystem::Get().SubmitTask(MakeCookTask(*this, vpath, completed, total_tasks)));
        }

        for (const JobHandle<void>& handle : cook_handles)
        {
            handle.Wait();
        }
        ConsoleLog(ELogLevel::Info, "All {} cook tasks completed.", total_tasks);
    }

    ConsoleLog(
        ELogLevel::Info,
        "ScanWorkspace Complete: new={}, dirty={}, clean={}, moved={} in: {}",
        new_count, dirty_count, clean_count, moved_count, root_path
    );
}

Optional<MetaFileContent> EditorAssetSubsystem::EnsureMetaFile(const Path& source_path)
{
    ZoneScopedN("EditorAssetSubsystem::EnsureMetaFile");

    // .meta가 있는지 확인
    if (asset_meta::Exists(source_path))
    {
        // 있다면 Load
        if (auto existing_content = asset_meta::Load(source_path))
        {
            return existing_content;
        }

        ConsoleLog(ELogLevel::Error, "EnsureMetaFile: .meta exists but failed to load for {}. Aborting to prevent data loss.", source_path);
        return NullOpt;
    }

    // 새 MetaFileContent 생성
    MetaFileContent content;
    content.metadata = {
        .guid = Guid::NewGuid(),
        .source_hash = sha256::HashFile(source_path),
        .source_mtime = fs::LastWriteTime(source_path).ValueOrDefault(),
        .source_size = static_cast<u64>(fs::FileSize(source_path).ValueOrDefault()),
        .cache_version = 1,
    };

    // Translator에 맞는 기본 ImportProfile 설정
    if (const auto translator_type = importer->FindTranslatorTypeId(source_path))
    {
        content.import_settings = preset_manager.GetDefaultProfile(*translator_type);
    }

    if (!asset_meta::Save(source_path, content))
    {
        ConsoleLog(ELogLevel::Error, "Failed to create .meta for: {}", source_path);
        return NullOpt;
    }

    ConsoleLog(ELogLevel::Info, "Created .meta for: {}", source_path);
    return content;
}

bool EditorAssetSubsystem::CookAsset(const VPath& file_vpath)
{
    ZoneScopedN("EditorAssetSubsystem::CookAsset");

    // 이중 Cook 방지 (병렬 dispatch 또는 DDC miss handler 동시 호출에 대비)
    {
        std::scoped_lock lock{ cooking_mutex };
        if (currently_cooking.Contains(file_vpath))
        {
            ConsoleLog(ELogLevel::Debug, "CookAsset: Already cooking, skipping: {}", file_vpath);
            return false;
        }
        currently_cooking.Insert(file_vpath);
    }
    SE_SCOPE_DEFER {
        std::scoped_lock lock{ cooking_mutex };
        currently_cooking.Remove(file_vpath);
    };

    // VPath -> 물리 경로 변환 (파일 I/O에 필요)
    const auto physical_opt = VFS::Resolve(file_vpath);
    if (!physical_opt.HasValue())
    {
        ConsoleLog(ELogLevel::Error, "CookAsset: Failed to resolve VPath: {}", file_vpath);
        return false;
    }
    const Path& file_path = *physical_opt;

    // .meta에서 ImportProfile 획득 (없으면 기본값)
    auto meta_content_opt = asset_meta::Load(file_path);

    // 있는데 읽지 못한 .meta를 기본값으로 쿡하면 새 GUID로 덮어써 기존 참조가 끊기므로 중단
    if (!meta_content_opt && asset_meta::Exists(file_path))
    {
        ConsoleLog(ELogLevel::Error, "CookAsset: .meta exists but failed to load for {}. Aborting to prevent data loss.", file_path);
        return false;
    }

    ImportProfile import_profile = meta_content_opt
        .Map([](const MetaFileContent& content)
        {
            return content.import_settings;
        })
        .ValueOrDefault();

    // .meta에서 ProcessorStack 복원
    Optional<PipelineProcessorStack> stack_opt;
    if (meta_content_opt.HasValue() && !meta_content_opt->processor_stack.IsEmpty())
    {
        PipelineProcessorStack stack;

        for (const ProcessorEntry& entry : meta_content_opt->processor_stack)
        {
            if (!entry.enabled)
            {
                continue;
            }

            const TypeId processor_type = entry.processor_type;
            const auto info = TypeRegistry::Get().Find(processor_type);
            const auto ops = ValueOpsRegistry::Get().Find(processor_type);
            const auto record = TypeRecordRegistry::Get().Find(processor_type);
            if (!info || !ops || !ops->new_object || !record)
            {
                ConsoleLog(
                    ELogLevel::Warning,
                    "CookAsset: Processor type not found or not constructible: {:#x}",
                    processor_type.Value()
                );
                continue;
            }

            if (!IsA<IPipelineProcessor>(processor_type))
            {
                ConsoleLog(
                    ELogLevel::Warning,
                    "CookAsset: Processor type does not implement IPipelineProcessor (Skipping): {}",
                    info->name
                );
                continue;
            }

            // new_object는 new T로 만들므로 IPipelineProcessor의 가상 소멸자로 해제할 수 있음
            void* raw = ops->new_object();
            IPipelineProcessor* processor = static_cast<IPipelineProcessor*>(
                CastById(raw, processor_type, TypeId::Of<IPipelineProcessor>(), *record)
            );

            stack.AddProcessor(std::unique_ptr<IPipelineProcessor>(processor));
        }

        stack_opt.Emplace(std::move(stack));
    }

    AssetRegistry& registry = asset_subsystem->GetRegistry();
    DerivedDataCache& ddc = asset_subsystem->GetDDC();

    // MetaFileContent 갱신 준비
    MetaFileContent updated_content = std::move(meta_content_opt).ValueOrDefault();

    // 기존 sub-asset의 GUID와 dependencies를 이름 기준으로 임시 보존
    // (설정 변경으로 sub-asset 목록이 달라져도 동일 이름은 GUID를 재사용)
    HashMap<String, Guid> prev_sub_guids;
    HashMap<String, Array<AssetDependencyEntry>> prev_sub_deps;
    for (const SubAssetMeta& old_sub : updated_content.metadata.sub_assets)
    {
        prev_sub_guids.Insert(old_sub.name, old_sub.guid);
        if (!old_sub.dependencies.IsEmpty())
        {
            prev_sub_deps.Insert(old_sub.name, old_sub.dependencies);
        }
    }
    updated_content.metadata.sub_assets.Clear();

    // ImportContext 구성: prev_sub_guids를 reserved로 전달, 신규 GUID는 ImportResult 루프에서 sub_assets에 반영됨
    Array<std::pair<String, Guid>> newly_allocated_sub_guids;
    ImportContext import_ctx = {
        .reserved_sub_guids = prev_sub_guids,
        .registry = registry,
        .out_allocated_sub_guids = newly_allocated_sub_guids,
    };

    // Import 수행
    const auto result_exp = importer->Import(file_path, import_ctx, import_profile, stack_opt);
    if (result_exp.HasError())
    {
        ConsoleLog(ELogLevel::Error, "Cook failed: {}", result_exp.Error().What());
        return false;
    }
    const ImportResult& result = result_exp.Value();

    // 해시 및 파일 메타 계산
    const ContentHash source_hash = sha256::HashFile(file_path);
    constexpr u32 CURRENT_CACHE_VERSION = 1; // TODO: 캐시 버전이 여러곳에서 관리되고 있음.
    const u64 file_mtime = fs::LastWriteTime(file_path).ValueOrDefault();
    const u64 file_size = static_cast<u64>(fs::FileSize(file_path).ValueOrDefault());

    // Import Settings 해시 계산
    const auto settings_hash_result = import_profile.ComputeSettingsHash();
    if (settings_hash_result.HasError())
    {
        ConsoleLog(ELogLevel::Error, "CookAsset: failed to hash import settings of {}: {}", file_path, settings_hash_result.Error());
        return false;
    }
    const ContentHash settings_hash = settings_hash_result.Value();

    updated_content.metadata.source_hash = source_hash;
    updated_content.metadata.source_mtime = file_mtime;
    updated_content.metadata.source_size = file_size;
    updated_content.metadata.cache_version = CURRENT_CACHE_VERSION;
    updated_content.metadata.settings_hash = settings_hash;

    // Reimport 시 ImportSettings 변경으로 sub-asset 목록이 달라질 수 있으므로
    // 이전 Cook의 Registry 항목을 먼저 제거하여 stale 항목을 방지
    registry.UnregisterByPath(file_vpath);

    // Primary GUID 보장
    if (!updated_content.metadata.guid.IsValid())
    {
        updated_content.metadata.guid = Guid::NewGuid();
    }

    // Registry 및 DDC 갱신
    // node->GetUid() == AssetId.guid 불변식이 성립하므로 entry.asset_id를 직접 사용
    for (const ImportedAsset& entry : result.GetEntries())
    {
        if (!entry.asset)
        {
            continue;
        }

        const TypeId asset_type = entry.asset->GetTypeRecord()->id;
        AssetPath asset_path = AssetPath{ file_vpath, entry.name };
        const AssetId asset_id = entry.asset_id;

        // Meta에 Sub-asset 정보 추가
        updated_content.metadata.sub_assets.Push({
            .name = entry.name,
            .guid = asset_id.GetGuid(),
            .type = asset_type,
            .dependencies = entry.dependencies.IsEmpty() ? prev_sub_deps.Find(entry.name).Copy().ValueOrDefault() : entry.dependencies,
        });

        // Registry 등록
        AssetMetadata sub_meta = updated_content.metadata;
        sub_meta.guid = asset_id.GetGuid();

        registry.RegisterAsset(asset_id, asset_type, std::move(asset_path), std::move(sub_meta));

        // DDC 굽기 (직렬화)
        if (!source_hash.IsZero())
        {
            Array<u8> payload = AssetSubsystem::SerializeAssetPayload(*entry.asset);
            if (!payload.IsEmpty())
            {
                ddc.Store(asset_id.GetGuid(), {
                    .source_hash = source_hash,
                    .cache_version = CURRENT_CACHE_VERSION,
                    .payload = std::move(payload),
                });
            }
        }

        // AssetPool 등록은 Callback 후 자동으로 이루어짐
        // [AssetSubsystem::LoadInternal 참고]
        // TODO: Hot-reload 시 AssetPool::FindOrCreate + ExchangeAsset으로 메모리 교체
    }

    // AssetDependencyGraph 동기화 (각 sub-asset의 개별 의존성 사용)
    for (const SubAssetMeta& sub : updated_content.metadata.sub_assets)
    {
        SyncDependencies(AssetId{ sub.guid }, sub.dependencies);
    }

    // .meta 파일 갱신 (위 루프에서 sub_assets가 이미 갱신된 상태, atomic write)
    if (!asset_meta::Save(file_path, updated_content))
    {
        ConsoleLog(ELogLevel::Warning, "CookAsset: Failed to update .meta for: {}", file_path);
    }

    ConsoleLog(ELogLevel::Debug, "Successfully cooked {} assets from: {}", result.GetCount(), file_path);
    return true;
}

bool EditorAssetSubsystem::ImportExternalFile(const Path& source_path)
{
    ZoneScopedN("EditorAssetSubsystem::ImportExternalFile");

    // Import 가능한 파일인지 확인
    if (!importer->CanImport(source_path))
    {
        ConsoleLog(ELogLevel::Warning, "ImportExternalFile: Unsupported file type: {}", source_path);
        return false;
    }

    // AssetBrowser에서 포커싱된 디렉토리를 드롭 대상으로 사용
    const Path& content_dir = GetActiveContentDir();
    if (content_dir.IsEmpty())
    {
        ConsoleLog(ELogLevel::Error, "ImportExternalFile: No folder selected in Asset Browser");
        return false;
    }

    ConsoleLog(ELogLevel::Info, "ImportExternalFile: Starting import of '{}' -> '{}'", source_path, content_dir);

    // 파일을 대상 디렉토리로 복사
    const Optional<String> filename = source_path.FileName();
    if (!filename)
    {
        ConsoleLog(ELogLevel::Error, "ImportExternalFile: Cannot extract filename from: {}", source_path);
        return false;
    }
    const Path dest_path = content_dir / *filename;
    if (dest_path.Exists())
    {
        ConsoleLog(ELogLevel::Warning, "ImportExternalFile: File already exists, overwriting: {}", dest_path);
    }

    if (!fs::Copy(source_path, dest_path))
    {
        ConsoleLog(ELogLevel::Error, "ImportExternalFile: Failed to copy {} -> {}", source_path, dest_path);
        return false;
    }

    // TODO: 나중에 여기서 바로 ImportSetting을 바꿀 수 있도록 개선
    // .meta 생성
    if (!EnsureMetaFile(dest_path))
    {
        ConsoleLog(ELogLevel::Error, "ImportExternalFile: Failed to create .meta for: {}", dest_path);
        return false;
    }

    auto file_vpath_opt = VFS::Unresolve(dest_path);
    if (!file_vpath_opt)
    {
        ConsoleLog(ELogLevel::Error, "ImportExternalFile: Failed to resolve VPath for: {}", dest_path);
        return false;
    }

    // Cook은 백그라운드에서 비동기 실행
    JobSystem::Get().DispatchTask(MakeImportCookTask(*this, std::move(file_vpath_opt).Value()));
    return true;
}

void EditorAssetSubsystem::RegisterFromMeta(const VPath& source_vpath, const AssetMetadata& meta)
{
    ZoneScopedN("EditorAssetSubsystem::RegisterFromMeta");

    AssetRegistry& registry = asset_subsystem->GetRegistry();

    // Sub-asset 목록이 비어있으면 아직 Import가 안 된 상태이므로 스킵
    if (meta.sub_assets.IsEmpty())
    {
        return;
    }

    // 각 Sub-asset을 Registry에 등록
    // TODO(memory): 현재 sub_meta = meta를 sub-asset마다 복사하므로, N개의 sub-asset이 있으면
    //   sub_assets[] 배열이 N번 복제됨 (O(N²) 메모리). AssetRecord를 shared_ptr<AssetFileMetadata>로
    //   분리하면 파일 수준 데이터를 한 번만 저장할 수 있음.
    for (const SubAssetMeta& sub : meta.sub_assets)
    {
        const AssetId asset_id{ sub.guid };
        AssetPath asset_path{ source_vpath, sub.name };

        AssetMetadata sub_meta = meta;
        sub_meta.guid = sub.guid;

        registry.RegisterAsset(asset_id, sub.type, std::move(asset_path), std::move(sub_meta));
    }
}

bool EditorAssetSubsystem::IsAssetDirty(const Path& source_path, const MetaFileContent& content) const
{
    const AssetMetadata& meta = content.metadata;

    // 소스 파일 변경 확인 (mtime -> size -> SHA256 순서)
    const u64 current_mtime = fs::LastWriteTime(source_path).ValueOrDefault();
    if (current_mtime != meta.source_mtime)
    {
        const u64 current_size = static_cast<u64>(fs::FileSize(source_path).ValueOrDefault());
        if (current_size != meta.source_size)
        {
            return true;
        }

        // mtime 변경 + size 동일 -> SHA256 해시로 최종 확인
        // (git branch 전환, touch 등으로 mtime만 바뀐 경우 불필요한 reimport 방지)
        const ContentHash current_hash = sha256::HashFile(source_path);
        if (current_hash != meta.source_hash)
        {
            return true;
        }
    }

    // Import 설정 변경 확인
    // settings_hash가 zero이면 한 번도 쿡되지 않은 상태이므로 건너뜀 (is_new로 처리)
    if (!meta.settings_hash.IsZero())
    {
        // 해시를 못 구하면 바뀐 것으로 보고 다시 쿡해, 쿡에서 오류가 드러나게 함
        const auto current_settings_hash = content.import_settings.ComputeSettingsHash();
        if (current_settings_hash.HasError() || current_settings_hash.Value() != meta.settings_hash)
        {
            return true;
        }
    }

    return false;
}

void EditorAssetSubsystem::SaveRegistrySnapshot()
{
    ZoneScopedN("EditorAssetSubsystem::SaveRegistrySnapshot");

    const AssetRegistry& registry = asset_subsystem->GetRegistry();
    const VPath snapshot_vpath = GetRegistrySnapshotVPath();
    const Path snapshot_path = VFS::ToPath(snapshot_vpath);
    if (snapshot_path.IsEmpty())
    {
        ConsoleLog(ELogLevel::Error, "SaveRegistrySnapshot: Failed to resolve VPath: {}", snapshot_vpath);
        return;
    }

    if (registry.SaveToFile(snapshot_path))
    {
        ConsoleLog(ELogLevel::Info, "Registry snapshot saved: {}", snapshot_vpath);
    }
}

bool EditorAssetSubsystem::LoadRegistrySnapshot()
{
    ZoneScopedN("EditorAssetSubsystem::LoadRegistrySnapshot");

    const VPath snapshot_vpath = GetRegistrySnapshotVPath();
    const auto snapshot_path_opt = VFS::Resolve(snapshot_vpath);
    if (!snapshot_path_opt.HasValue())
    {
        return false;
    }

    return asset_subsystem->GetRegistry().LoadFromFile(*snapshot_path_opt);
}

VPath EditorAssetSubsystem::GetRegistrySnapshotVPath()
{
    return VPath{ "Cache://registry.bin" };
}

void EditorAssetSubsystem::BuildDependencyGraph()
{
    ZoneScopedN("EditorAssetSubsystem::BuildDependencyGraph");

    const AssetRegistry& registry = asset_subsystem->GetRegistry();
    dep_graph.Clear();

    Array<VPath> all_paths;
    registry.VisitAllPaths([&](const VPath& source_vpath)
    {
        all_paths.Push(source_vpath);
    });

    // Registry에 등록된 모든 소스 파일을 순회하며, 각 sub-asset의 개별 의존성으로 그래프를 구축
    for (const VPath& source_vpath : all_paths)
    {
        const Array<AssetId> assets_in_file = registry.GetAssetsInFile(source_vpath);
        if (assets_in_file.IsEmpty())
        {
            continue;
        }

        // 파일의 SubAssetMeta 목록을 한 번만 읽음 (같은 파일의 모든 레코드가 동일한 sub_assets를 공유)
        Array<SubAssetMeta> sub_assets;
        registry.ReadRecord(assets_in_file.Front().Value(), [&](const AssetRecord& record)
        {
            sub_assets = record.metadata.sub_assets;
        });

        for (const SubAssetMeta& sub : sub_assets)
        {
            if (!sub.dependencies.IsEmpty())
            {
                SyncDependencies(AssetId{ sub.guid }, sub.dependencies);
            }
        }
    }

    ConsoleLog(ELogLevel::Info, "AssetDependencyGraph built: {} nodes", dep_graph.GetNodeCount());
}

void EditorAssetSubsystem::SyncDependencies(
    const AssetId& asset_id,
    ArrayView<const AssetDependencyEntry> dependencies
)
{
    if (dependencies.IsEmpty())
    {
        dep_graph.SetDependencies(asset_id, {});
        return;
    }

    const AssetRegistry& registry = asset_subsystem->GetRegistry();
    Array<AssetId> resolved_ids;
    resolved_ids.Reserve(dependencies.Len());

    for (const AssetDependencyEntry& entry : dependencies)
    {
        // 1. 명시적 GUID가 있으면 직접 사용
        if (entry.asset_guid.IsValid())
        {
            resolved_ids.Push(AssetId{ entry.asset_guid });
            continue;
        }

        // 2. VPath로 Registry에서 파일 내 에셋 ID를 찾음
        // asset_guid가 비어있으면 "파일 전체에 의존" - 파일 내 모든 sub-asset을 등록
        // TODO: entry.type (Hard/Soft/BuildOnly) 미반영 - 현재 모든 의존성을 Hard로 취급
        //       DependencyGraph가 type을 저장하도록 확장 시 반영 예정
        if (!entry.source_vpath.IsEmpty())
        {
            const VPath dep_vpath{ entry.source_vpath };
            const Array<AssetId> dep_assets = registry.GetAssetsInFile(dep_vpath);
            if (!dep_assets.IsEmpty())
            {
                for (const AssetId& dep_id : dep_assets)
                {
                    resolved_ids.Push(dep_id);
                }
            }
            else
            {
                ConsoleLog(
                    ELogLevel::Warning,
                    "SyncDependencies: Unresolved VPath dependency '{}' for asset '{}'",
                    entry.source_vpath, asset_id.GetGuid()
                );
            }
        }
        else
        {
            ConsoleLog(
                ELogLevel::Warning,
                "SyncDependencies: Dependency entry has no GUID and no VPath for asset '{}'", asset_id.GetGuid()
            );
        }
    }

    // 순환 의존성 검사 및 자기 참조 필터링은 SetDependencies 내부에서
    // unique_lock 하에 원자적으로 수행됨 (TOCTOU 방지)
    dep_graph.SetDependencies(asset_id, resolved_ids);
}
} // namespace se::editor


SE_REFLECT_BEGIN(se::editor::EditorAssetSubsystem)
    SE_BASE(se::LegacySubsystemBase)
    SE_BASE(se::IUpdatable)
    SE_FIELD(asset_subsystem)
    SE_FIELD(input_subsystem)
    SE_FIELD(file_watcher)
    SE_FIELD(shader_recompiler)
    SE_FIELD(importer)
    SE_FIELD(preset_manager)
    SE_FIELD(dep_graph)
    SE_FIELD(cooking_mutex)
    SE_FIELD(currently_cooking)
    SE_FIELD(file_drop_handle)
    SE_FIELD(active_content_dir)
SE_REFLECT_END()
