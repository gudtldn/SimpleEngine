#pragma once

#include "Asset/ShaderRecompiler.h"

#include "SimpleEditor/Asset/AssetDependencyGraph.h"
#include "SimpleEditor/Asset/ImportPresetManager.h"
#include "SimpleEditor/Core/FileWatcher.h"

#include "SimpleEngine/Asset/AssetMetadata.h"
#include "SimpleEngine/Asset/AssetSubsystem.h"
#include "SimpleEngine/Core/Container/ArrayView.h"
#include "SimpleEngine/Core/Container/HashSet.h"
#include "SimpleEngine/Core/Functional/MultiDelegate.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/IUpdatable.h"
#include "SimpleEngine/Core/Subsystem/SubsystemBase.h"
#include "SimpleEngine/Core/Types/Path.h"
#include "SimpleEngine/Core/Types/VPath.h"

#include "tracy/Tracy.hpp"

#include <memory>
#include <mutex>


namespace se
{
class InputSubsystem;
}

namespace se::editor
{
class AssetImporter;
struct MetaFileContent;

/**
 * Editor 전용 에셋 서브시스템
 *
 * Core의 AssetSubsystem에 DDCMissHandler를 등록하여
 * Import 파이프라인을 연결하고, .meta 파일 관리 및 디렉토리 스캔 기능을 제공합니다.
 */
class EditorAssetSubsystem : public SubsystemBase, public IUpdatable
{
    friend struct ::se::Registrar<EditorAssetSubsystem>;

public:
    SE_RTTI(EditorAssetSubsystem)

    EditorAssetSubsystem();
    virtual ~EditorAssetSubsystem() override;

public:
    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;
    virtual void Update(f64 delta_time) override;

public:
    /**
     * 작업 공간(Workspace)의 디렉토리를 순회하며 에셋의 상태를 스캔하고 레지스트리를 갱신합니다.
     * Import 가능한 파일에 대해 .meta 파일을 보장하고, 변경(New/Dirty) 상태를 감지하여 등록합니다.
     * 발견된 VPath는 inout_found_vpaths에 누적됩니다.
     * @param root_path 스캔할 루트 디렉토리의 물리 경로
     * @param inout_found_vpaths 발견된 소스 파일의 VPath를 누적하는 Set (호출자가 관리)
     */
    void ScanWorkspace(const Path& root_path, HashSet<VPath>& inout_found_vpaths);

    /**
     * 소스 파일에 대한 .meta 파일이 존재하는지 확인하고,
     * 없으면 새로 생성합니다.
     * @param source_path 소스 파일의 물리 경로
     * @return .meta 파일이 존재하거나 생성에 성공하면 MetaFileContent
     */
    [[nodiscard]] Optional<MetaFileContent> EnsureMetaFile(const Path& source_path);

    /**
     * Asset을 Import하여 Registry 등록과 DDC 바이너리를 생성합니다.
     * .meta 파일이 존재하면 ImportProfile을 획득하여 Import에 전달합니다.
     * @param file_vpath 소스 파일의 가상 경로
     * @return 성공 여부
     */
    bool CookAsset(const VPath& file_vpath);

    /** 디렉토리 감시자 접근자 */
    [[nodiscard]] FileWatcher& GetFileWatcher() { return file_watcher; }

    /** DependencyGraph에 대한 읽기 전용 접근자 */
    [[nodiscard]] const AssetDependencyGraph& GetDependencyGraph() const { return dep_graph; }

    /**
     * 외부 파일을 Content 디렉토리로 복사하고 Import합니다.
     * OS Drag & Drop으로 받은 파일을 처리하는 데 사용합니다.
     * @param source_path 드롭된 파일의 물리 경로
     * @return Import 성공 여부
     */
    bool ImportExternalFile(const Path& source_path);

    /** 에셋 브라우저에서 포커싱된 디렉토리를 설정합니다. */
    void SetActiveContentDir(const Path& path) { active_content_dir = path; }

    /** 에셋 브라우저에서 포커싱된 디렉토리를 가져옵니다. */
    [[nodiscard]] const Path& GetActiveContentDir() const { return active_content_dir; }

private:
    /**
     * .meta 파일에서 메타데이터를 읽어 AssetRegistry에 등록합니다.
     * @param source_vpath 소스 파일의 가상 경로
     * @param meta 메타데이터
     */
    void RegisterFromMeta(const VPath& source_vpath, const AssetMetadata& meta);

    /**
     * 소스 파일과 import 설정의 변경 여부를 판별합니다.
     * mtime 비교 -> size 비교 -> source hash 비교 -> settings hash 비교 순서의 단계적 검증을 수행합니다.
     * @param source_path 소스 파일의 물리 경로
     * @param content .meta 파일 전체 내용 (metadata + import_settings)
     * @return 소스 파일 또는 import 설정이 수정되었으면 true
     */
    [[nodiscard]] bool IsAssetDirty(const Path& source_path, const MetaFileContent& content) const;

    /** Registry를 바이너리 파일로 저장합니다. (에디터 종료 시 호출) */
    void SaveRegistrySnapshot();

    /** 바이너리 스냅샷에서 Registry를 복원합니다. */
    [[nodiscard]] bool LoadRegistrySnapshot();

    /** Registry 스냅샷 파일의 가상 경로를 반환합니다. */
    [[nodiscard]] static VPath GetRegistrySnapshotVPath();

    /**
     * Registry에 등록된 모든 에셋의 메타데이터를 읽어 DependencyGraph를 구축합니다.
     * ScanWorkspace 완료 직후 호출됩니다.
     */
    void BuildDependencyGraph();

    /**
     * 단일 에셋의 의존성 항목을 AssetId로 변환하여 DependencyGraph에 동기화합니다.
     * @param asset_id 의존성을 갱신할 에셋의 ID
     * @param dependencies .meta에서 읽은 의존성 항목 목록
     */
    void SyncDependencies(const AssetId& asset_id, ArrayView<const AssetDependencyEntry> dependencies);

private:
    SE_ANNOTATE(asset_subsystem, Ignore)
    AssetSubsystem* asset_subsystem = nullptr;

    SE_ANNOTATE(input_subsystem, Ignore)
    InputSubsystem* input_subsystem = nullptr;

    SE_ANNOTATE(file_watcher, Ignore)
    FileWatcher file_watcher;

    SE_ANNOTATE(shader_recompiler, Ignore)
    ShaderRecompiler shader_recompiler;

    SE_ANNOTATE(importer, Ignore)
    std::unique_ptr<AssetImporter> importer;

    SE_ANNOTATE(preset_manager, Ignore)
    ImportPresetManager preset_manager;

    SE_ANNOTATE(dep_graph, Ignore)
    AssetDependencyGraph dep_graph;

    SE_ANNOTATE(cooking_mutex, Ignore)
    TracyLockable(std::mutex, cooking_mutex);
    HashSet<VPath> currently_cooking;

    SE_ANNOTATE(file_drop_handle, Ignore)
    ScopedDelegateHandle file_drop_handle;

    Path active_content_dir;
};
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::EditorAssetSubsystem)
