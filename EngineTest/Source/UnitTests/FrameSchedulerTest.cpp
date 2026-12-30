#include "gtest/gtest.h"

#include "SimpleEngine/App/Application.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Subsystem/FrameScheduler.h"
#include "SimpleEngine/Core/Subsystem/SubsystemCollection.h"


using namespace se;


namespace se_frame_scheduler_test
{
// Update 단계에서 실행된 순서를 기록합니다.
String update_events;

class FakeWindow final : public SubsystemBase
{
public:
    SE_RTTI(FakeWindow)

    bool Initialize() override { return true; }
    void Release() override {}

    void RegisterFrameSchedule(FrameScheduler& scheduler) override
    {
        scheduler.Add(EFramePhase::Update, [] { update_events += "Window "; });
    }
};

class FakeViewport final : public SubsystemBase
{
public:
    SE_RTTI(FakeViewport)

    using Requires = traits::TypeList<FakeWindow>;

    bool Initialize() override { return true; }
    void Release() override {}

    void RegisterFrameSchedule(FrameScheduler& scheduler) override
    {
        scheduler.Add(EFramePhase::Update, [] { update_events += "Viewport "; });
    }
};
} // namespace se_frame_scheduler_test

SE_DECLARE_REFLECTION(se_frame_scheduler_test::FakeWindow)
SE_DECLARE_REFLECTION(se_frame_scheduler_test::FakeViewport)

SE_REFLECT_BEGIN(se_frame_scheduler_test::FakeWindow)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_frame_scheduler_test::FakeViewport)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

using namespace se_frame_scheduler_test;


TEST(FrameSchedulerTest, RunsFunctionsOfRequestedPhaseOnly)
{
    String events;
    FrameScheduler scheduler;
    scheduler.Add(EFramePhase::Render, [&events] { events += "Render "; });
    scheduler.Add(EFramePhase::FrameBegin, [&events] { events += "FrameBegin "; });
    scheduler.Add(EFramePhase::Update, [&events] { events += "Update "; });

    scheduler.Schedule(EFramePhase::Update);

    EXPECT_STREQ(events.CStr(), "Update ");
}

TEST(FrameSchedulerTest, RunsInPhaseOrderRegardlessOfAddOrder)
{
    String events;
    FrameScheduler scheduler;
    scheduler.Add(EFramePhase::FrameEnd, [&events] { events += "FrameEnd "; });
    scheduler.Add(EFramePhase::Update, [&events] { events += "Update "; });
    scheduler.Add(EFramePhase::Render, [&events] { events += "Render "; });
    scheduler.Add(EFramePhase::FrameBegin, [&events] { events += "FrameBegin "; });
    scheduler.Add(EFramePhase::PostUpdate, [&events] { events += "PostUpdate "; });
    scheduler.Add(EFramePhase::FixedUpdate, [&events] { events += "FixedUpdate "; });
    scheduler.Add(EFramePhase::PreUpdate, [&events] { events += "PreUpdate "; });

    // EFramePhase 선언 순서대로 모든 단계를 실행
    for (usize i = 0; i < enum_utility::Count<EFramePhase>(); ++i)
    {
        scheduler.Schedule(static_cast<EFramePhase>(i));
    }

    EXPECT_STREQ(events.CStr(), "FrameBegin PreUpdate FixedUpdate Update PostUpdate Render FrameEnd ");
}

TEST(FrameSchedulerTest, RunsSamePhaseInAddOrder)
{
    String events;
    FrameScheduler scheduler;
    scheduler.Add(EFramePhase::Update, [&events] { events += "First "; });
    scheduler.Add(EFramePhase::Update, [&events] { events += "Second "; });
    scheduler.Add(EFramePhase::Update, [&events] { events += "Third "; });

    scheduler.Schedule(EFramePhase::Update);

    EXPECT_STREQ(events.CStr(), "First Second Third ");
}

TEST(FrameSchedulerTest, RunsRequiredSubsystemFirst)
{
    update_events.Clear();

    // 이름순으로는 Viewport가 Window보다 앞섭니다.
    Application application;
    SubsystemCollection collection;
    collection.Add<FakeViewport>();
    collection.Add<FakeWindow>();
    ASSERT_TRUE(collection.Initialize(application));

    FrameScheduler scheduler;
    collection.RegisterFrameSchedule(scheduler);
    scheduler.Schedule(EFramePhase::Update);

    EXPECT_STREQ(update_events.CStr(), "Window Viewport ");
}
