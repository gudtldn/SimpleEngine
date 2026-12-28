#include "SimpleEngine/Core/Subsystem/FrameScheduler.h"


namespace se
{
void FrameScheduler::Add(EFramePhase phase, UniqueFunction<void()>&& func)
{
    const usize phase_idx = std::to_underlying(phase);
    phases[phase_idx].Push(std::move(func));
}

void FrameScheduler::Schedule(EFramePhase phase) const
{
    const usize phase_idx = std::to_underlying(phase);
    for (const auto& func : phases[phase_idx])
    {
        func();
    }
}

void FrameScheduler::Clear()
{
    for (auto& funcs : phases)
    {
        funcs.Clear();
    }
}
} // namespace se
