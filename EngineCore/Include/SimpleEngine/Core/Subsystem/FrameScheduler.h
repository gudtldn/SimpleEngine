#pragma once

#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/Container/FixedArray.h"
#include "SimpleEngine/Core/Functional/UniqueFunction.h"
#include "SimpleEngine/Core/Subsystem/FramePhase.h"

#include <utility>


namespace se
{
/**
 * 매 프레임 실행할 함수를 EFramePhase 단계별로 관리합니다.
 */
class SE_CORE_API FrameScheduler
{
public:
    FrameScheduler() = default;
    ~FrameScheduler() = default;

    FrameScheduler(const FrameScheduler&) = delete;
    FrameScheduler& operator=(const FrameScheduler&) = delete;
    FrameScheduler(FrameScheduler&&) = default;
    FrameScheduler& operator=(FrameScheduler&&) = default;

    /** phase 단계에서 매 프레임 실행할 함수를 등록합니다. */
    void Add(EFramePhase phase, UniqueFunction<void()>&& func);

    /** phase 단계에 등록된 함수를 등록한 순서대로 실행합니다. */
    void Schedule(EFramePhase phase) const;

private:
    static constexpr usize PHASE_SIZE = std::to_underlying(EFramePhase::Count);

    // Phase별 실행 함수 목록
    FixedArray<Array<UniqueFunction<void()>>, PHASE_SIZE> phases;
};
} // namespace se
