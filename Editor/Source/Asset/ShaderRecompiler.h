#pragma once

#include "SimpleEditor/ShaderCook/ShaderCompiler.h"
#include "SimpleEditor/ShaderCook/ShaderCooker.h"

#include <memory>


namespace se
{
class DerivedDataCache;
class InputSubsystem;
class RenderSubsystem;
} // namespace se

namespace se::editor
{
/**
 * 셰이더 쿡 및 핫 리로드를 담당합니다.
 * 시작할 때 셰이더를 DDC에 쿡하고, F5를 누르면 바뀐 셰이더만 다시 쿡해 파이프라인을 비웁니다.
 */
class ShaderRecompiler
{
public:
    /** 컴파일러를 생성하고 모든 셰이더를 쿡합니다. */
    void Initialize(DerivedDataCache& in_ddc, const RenderSubsystem& in_render_subsystem);

    /** 컴파일러를 해제합니다. */
    void Release();

    /** F5 입력을 확인해 바뀐 셰이더를 다시 쿡합니다. */
    void Update(const InputSubsystem& input);

private:
    /** 셰이더 폴더를 모두 쿡하고, 새로 쿡한 셰이더 개수를 반환합니다. 최신인 셰이더는 건너뜁니다. */
    u32 CookAll() const; // NOLINT(*-use-nodiscard)

    /** 바뀐 셰이더를 다시 쿡하고, 하나라도 쿡했으면 셰이더와 파이프라인 캐시를 비웁니다. */
    void RecookChanged() const;

private:
    DerivedDataCache* ddc = nullptr;
    const RenderSubsystem* render_subsystem = nullptr;
    std::unique_ptr<ShaderCompiler> compiler;
    std::unique_ptr<ShaderCooker> cooker;
};
} // namespace se::editor
