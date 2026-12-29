#pragma once

#include "SimpleEngine/Asset/AssetHandle.h"
#include "SimpleEngine/Asset/AssetPath.h"
#include "SimpleEngine/Asset/AssetPayload.h"
#include "SimpleEngine/Core/Concurrency/Coroutine/JobTask.h"
#include "SimpleEngine/Core/Container/HashSet.h"
#include "SimpleEngine/Core/Functional/Function.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemBase.h"
#include "SimpleEngine/Core/Types/VPath.h"

#include "tracy/Tracy.hpp"

#include <condition_variable>
#include <memory>
#include <mutex>
#include <utility>


namespace se
{
// forward declaration
class AssetPool;
class AssetRegistry;
class DerivedDataCache;
class FrameClock;
class AssetSubsystem;

// DDC Miss Handler
using DDCMissHandler = Function<bool(AssetSubsystem& subsystem, const VPath& file_path)>;

/**
 * Asset 로딩, 캐싱, DDC 통합을 관리하는 Core 서브시스템
 *
 * 로딩 흐름:
 *   1. Registry에서 AssetId 조회
 *   2. AssetPool(메모리) Hit -> 즉시 반환
 *   3. DDC Hit (source_hash/cache_version 일치) -> 역직렬화 -> Pool 적재 -> 반환
 *   4. DDC Miss -> (Editor) Import 파이프라인 실행 -> DDC에 저장 -> Pool 적재 -> 반환
 *   5. DDC Miss Handler 미등록 (런타임 fallback) -> Invalid Handle
 */
class SE_CORE_API AssetSubsystem : public LegacySubsystemBase
{
    friend struct ::se::Registrar<AssetSubsystem>;

public:
    SE_RTTI(AssetSubsystem)

    AssetSubsystem();
    virtual ~AssetSubsystem() override;

public:
    //~ Begin LegacySubsystemBase
    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;
    //~ End LegacySubsystemBase

public:
    /** DDC Miss 시 호출될 핸들러를 등록합니다. */
    void SetDDCMissHandler(DDCMissHandler handler);

    /**
     * 지정된 경로의 Asset을 로드하고 Handle을 반환합니다.
     * @param asset_path Asset 경로 (예: "meshes/model.fbx#Mesh_01")
     * @param scope 에셋의 수명 범위 및 관리 우선순위 (기본값: Scene)
     */
    template <typename T>
        requires std::derived_from<T, AssetBase>
    [[nodiscard]] AssetHandle<T> Load(const AssetPath& asset_path, EScopeLayer scope = EScopeLayer::Scene);

    /**
     * 지정된 경로의 Asset을 비동기로 로드합니다.
     *
     * DDC hit 시 AsyncFileIO를 통해 비동기 I/O를 수행합니다.
     * DDC miss 시 워커 스레드에서 동기 LoadInternal()로 fallback합니다.
     * 어느 경우든 호출 스레드는 블로킹되지 않습니다.
     *
     * @param asset_path Asset 경로 (예: "meshes/model.fbx#Mesh_01")
     * @param scope 에셋의 수명 범위 및 관리 우선순위 (기본값: Scene)
     * @return co_await로 대기 가능한 JobTask. 완료 시 AssetHandle<T>를 반환합니다.
     */
    template <typename T>
        requires std::derived_from<T, AssetBase>
    [[nodiscard]] JobTask<AssetHandle<T>> LoadAsync(AssetPath asset_path, EScopeLayer scope = EScopeLayer::Scene);

    /**
     * 캐시에서 Asset을 찾습니다. (Import 수행 안함)
     * @param asset_id Asset의 고유 ID
     */
    template <typename T>
        requires std::derived_from<T, AssetBase>
    [[nodiscard]] AssetHandle<T> Find(const AssetId& asset_id) const;

    /** Asset payload를 프레임 마지막에 안전하게 해제할 수 있도록 대기 큐(Pending Queue)에 삽입합니다. */
    void DeferRelease(AssetPayload payload);

    /** 프레임 끝에서 대기 큐(Pending Queue)를 정리합니다. */
    void EndFrame();

    /**
     * Built-In 에셋을 Global scope로 영구 등록합니다.
     * @param asset_id 등록할 well-known AssetId
     * @param asset 등록할 에셋 인스턴스
     */
    template <typename T>
        requires std::derived_from<T, AssetBase>
    [[nodiscard]] AssetHandle<T> RegisterBuiltin(const AssetId& asset_id, std::unique_ptr<T> asset);

public:
    /** Asset을 DDC payload(루트 타입과 스키마 해시를 담은 Binary 파일)로 직렬화합니다. 실패하면 빈 배열을 반환합니다. */
    [[nodiscard]] static Array<u8> SerializeAssetPayload(const AssetBase& asset);

    /**
     * DDC payload에서 Asset을 역직렬화하여 AssetPayload로 반환합니다.
     * ptr과 destructor가 분리된 상태로 반환되므로, SlotEntry에 직접 저장할 수 있습니다.
     * 루트 타입, 스키마 해시, 체크섬이 맞지 않거나 데이터가 손상되었으면 빈 AssetPayload를 반환합니다.
     */
    [[nodiscard]] static AssetPayload DeserializeAssetPayload(TypeId type_id, ArrayView<const u8> payload_view);

public:
    [[nodiscard]] FORCE_INLINE AssetPool& GetPool() const { return *pool; }
    [[nodiscard]] FORCE_INLINE AssetRegistry& GetRegistry() const { return *registry; }
    [[nodiscard]] FORCE_INLINE DerivedDataCache& GetDDC() const { return *ddc; }

private:
    enum class ESlotAcquireResult : u8
    {
        Loaded,   // 메모리 Cache Hit (handle_data를 즉시 반환 가능)
        Acquired, // BeginLoad 획득 성공 (DDC 읽기 진행)
        Failed,   // 타입 불일치
    };

    [[nodiscard]] HandleData LoadInternal(TypeId expected_type, const AssetPath& source_path, EScopeLayer scope);
    [[nodiscard]] JobTask<HandleData> LoadAsyncInternal(TypeId expected_type, AssetPath source_path, EScopeLayer scope);
    [[nodiscard]] HandleData FindInternal(TypeId expected_type, const AssetId& asset_id) const;
    [[nodiscard]] HandleTable& GetHandleTable() const;
    [[nodiscard]] HandleData RegisterBuiltinInternal(const AssetId& asset_id, TypeId type_id, AssetPayload payload, u64 asset_size);

    /**
     * 슬롯 상태를 확인하고 로딩 권한(BeginLoad)을 획득합니다.
     * @warning WaitForLoadComplete()가 블로킹이므로 코루틴 컨텍스트에서 호출 시 워커 스레드를 점유합니다.
     */
    [[nodiscard]] ESlotAcquireResult AcquireLoadSlot(HandleData handle_data, TypeId expected_type);

    /** 역직렬화된 payload를 SlotEntry에 커밋합니다. (메모리 추적 + 상태 전환 + 구 payload 지연 해제) */
    void CommitLoadedPayload(HandleData handle_data, AssetPayload payload, u64 payload_size, EScopeLayer scope);

private:
    SE_ANNOTATE(frame_clock, Ignore)
    const FrameClock* frame_clock = nullptr;

    SE_ANNOTATE(pool, Ignore)
    std::unique_ptr<AssetPool> pool;

    SE_ANNOTATE(registry, Ignore)
    std::unique_ptr<AssetRegistry> registry;

    SE_ANNOTATE(ddc, Ignore)
    std::unique_ptr<DerivedDataCache> ddc;

    SE_ANNOTATE(ddc_miss_handler, Ignore)
    DDCMissHandler ddc_miss_handler;

    SE_ANNOTATE(loading_mutex, Ignore)
    TracyLockable(std::mutex, loading_mutex);

    SE_ANNOTATE(import_cv, Ignore)
    std::condition_variable_any import_cv;    // 하나의 스레드에서만 Import를 보장하는 cv

    HashSet<VPath> files_currently_importing; // 현재 Import 중인 File 목록
};

template <typename T>
    requires std::derived_from<T, AssetBase>
AssetHandle<T> AssetSubsystem::Load(const AssetPath& asset_path, EScopeLayer scope)
{
    if (HandleData handle_data = LoadInternal(TypeId::Of<T>(), asset_path, scope))
    {
        return AssetHandle<T>{ handle_data, &GetHandleTable() };
    }
    return {};
}

template <typename T>
    requires std::derived_from<T, AssetBase>
JobTask<AssetHandle<T>> AssetSubsystem::LoadAsync(AssetPath asset_path, EScopeLayer scope)
{
    if (HandleData handle_data = co_await LoadAsyncInternal(TypeId::Of<T>(), std::move(asset_path), scope))
    {
        co_return AssetHandle<T>{ handle_data, &GetHandleTable() };
    }
    co_return {};
}

template <typename T>
    requires std::derived_from<T, AssetBase>
AssetHandle<T> AssetSubsystem::Find(const AssetId& asset_id) const
{
    if (HandleData handle_data = FindInternal(TypeId::Of<T>(), asset_id))
    {
        return AssetHandle<T>{ handle_data, &GetHandleTable() };
    }
    return {};
}

template <typename T>
    requires std::derived_from<T, AssetBase>
AssetHandle<T> AssetSubsystem::RegisterBuiltin(const AssetId& asset_id, std::unique_ptr<T> asset)
{
    const AssetPayload payload = {
        .ptr = asset.get(),
        .destructor = [](void* p) noexcept { delete static_cast<T*>(p); },
    };

    if (HandleData handle_data = RegisterBuiltinInternal(asset_id, TypeId::Of<T>(), payload, sizeof(T)))
    {
        asset.release();
        return AssetHandle<T>{ handle_data, &GetHandleTable() };
    }
    return {};
}
} // namespace se

SE_DECLARE_REFLECTION(se::AssetSubsystem, SE_CORE_API)
