#include "gtest/gtest.h"

#include "SimpleEngine/App/Application.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Subsystem/SubsystemCollection.h"
#include "SimpleEngine/Core/Subsystem/SubsystemRegistration.h"

#include <algorithm>

using namespace se;


namespace se_subsystem_collection_test
{
// Initialize는 "+이름", Release는 "-이름"으로 호출 순서를 기록합니다.
String events;

class FakeWindow final : public SubsystemBase
{
public:
    SE_RTTI(FakeWindow)

    bool Initialize() override
    {
        events += "+Window ";
        return true;
    }

    void Release() override { events += "-Window "; }
};

class FakeInput final : public SubsystemBase
{
public:
    SE_RTTI(FakeInput)

    bool Initialize() override
    {
        events += "+Input ";
        return true;
    }

    void Release() override { events += "-Input "; }
};

class FakeViewport final : public SubsystemBase
{
public:
    SE_RTTI(FakeViewport)

    using Requires = Dependencies<FakeWindow, FakeInput>;

    bool Initialize() override
    {
        events += "+Viewport ";

        window = &GetRequired<FakeWindow>();
        const auto [required_window, required_input] = GetAllRequired();
        window_from_all = &required_window;
        input_from_all = &required_input;
        return true;
    }

    void Release() override { events += "-Viewport "; }

    FakeWindow* window = nullptr;
    FakeWindow* window_from_all = nullptr;
    FakeInput* input_from_all = nullptr;
};

class FailingSubsystem final : public SubsystemBase
{
public:
    SE_RTTI(FailingSubsystem)

    using Requires = Dependencies<FakeWindow>;

    bool Initialize() override
    {
        events += "+Failing ";
        return false;
    }

    void Release() override { events += "-Failing "; }
};

class CycleB;

class CycleA final : public SubsystemBase
{
public:
    SE_RTTI(CycleA)

    // Dependencies는 순환을 컴파일할 때 막으므로, 실행 중 검사를 테스트하려고 DependencyList를 직접 사용
    using Requires = se::detail::DependencyList<CycleB>;

    bool Initialize() override
    {
        events += "+CycleA ";
        return true;
    }

    void Release() override { events += "-CycleA "; }
};

class CycleB final : public SubsystemBase
{
public:
    SE_RTTI(CycleB)

    using Requires = se::detail::DependencyList<CycleA>;

    bool Initialize() override
    {
        events += "+CycleB ";
        return true;
    }

    void Release() override { events += "-CycleB "; }
};

class RegisteredSubsystem final : public SubsystemBase
{
public:
    SE_RTTI(RegisteredSubsystem)

    bool Initialize() override { return true; }
    void Release() override {}
};

SE_REGISTER_SUBSYSTEM(RegisteredSubsystem);

class ApplicationUser final : public SubsystemBase
{
public:
    SE_RTTI(ApplicationUser)

    bool Initialize() override
    {
        received_application = &GetApplication();
        return true;
    }

    void Release() override {}

    Application* received_application = nullptr;
};
} // namespace se_subsystem_collection_test

SE_DECLARE_REFLECTION(se_subsystem_collection_test::FakeWindow)
SE_DECLARE_REFLECTION(se_subsystem_collection_test::FakeInput)
SE_DECLARE_REFLECTION(se_subsystem_collection_test::FakeViewport)
SE_DECLARE_REFLECTION(se_subsystem_collection_test::FailingSubsystem)
SE_DECLARE_REFLECTION(se_subsystem_collection_test::CycleA)
SE_DECLARE_REFLECTION(se_subsystem_collection_test::CycleB)
SE_DECLARE_REFLECTION(se_subsystem_collection_test::RegisteredSubsystem)
SE_DECLARE_REFLECTION(se_subsystem_collection_test::ApplicationUser)

SE_REFLECT_BEGIN(se_subsystem_collection_test::FakeWindow)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_subsystem_collection_test::FakeInput)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_subsystem_collection_test::FakeViewport)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_subsystem_collection_test::FailingSubsystem)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_subsystem_collection_test::CycleA)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_subsystem_collection_test::CycleB)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_subsystem_collection_test::RegisteredSubsystem)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se_subsystem_collection_test::ApplicationUser)
    SE_BASE(se::SubsystemBase)
SE_REFLECT_END()

using namespace se_subsystem_collection_test;


class SubsystemCollectionTest : public testing::Test
{
protected:
    void SetUp() override { events.Clear(); }

    Application application;
};

TEST_F(SubsystemCollectionTest, InitializesDependenciesFirst)
{
    SubsystemCollection collection;
    collection.Add<FakeViewport>();
    collection.Add<FakeWindow>();
    collection.Add<FakeInput>();

    ASSERT_TRUE(collection.Initialize(application));

    // 의존 관계가 없는 Input과 Window는 이름순입니다.
    EXPECT_STREQ(events.CStr(), "+Input +Window +Viewport ");
}

TEST_F(SubsystemCollectionTest, GivesRequiredSubsystems)
{
    SubsystemCollection collection;
    collection.Add<FakeViewport>();
    collection.Add<FakeWindow>();
    collection.Add<FakeInput>();

    ASSERT_TRUE(collection.Initialize(application));

    const auto viewport = collection.TryGet<FakeViewport>();
    const auto window = collection.TryGet<FakeWindow>();
    const auto input = collection.TryGet<FakeInput>();
    ASSERT_TRUE(viewport && window && input);

    EXPECT_EQ(viewport->window, &*window);
    EXPECT_EQ(viewport->window_from_all, &*window);
    EXPECT_EQ(viewport->input_from_all, &*input);
}

TEST_F(SubsystemCollectionTest, GivesApplication)
{
    SubsystemCollection collection;
    collection.Add<ApplicationUser>();

    ASSERT_TRUE(collection.Initialize(application));

    const auto user = collection.TryGet<ApplicationUser>();
    ASSERT_TRUE(user);

    EXPECT_EQ(user->received_application, &application);
}

TEST_F(SubsystemCollectionTest, ReleasesInReverseOrder)
{
    SubsystemCollection collection;
    collection.Add<FakeViewport>();
    collection.Add<FakeWindow>();
    collection.Add<FakeInput>();
    ASSERT_TRUE(collection.Initialize(application));
    events.Clear();

    collection.Release();

    EXPECT_STREQ(events.CStr(), "-Viewport -Window -Input ");
    EXPECT_FALSE(collection.TryGet<FakeWindow>());
}

TEST_F(SubsystemCollectionTest, ReleasesOnlyInitializedSubsystemsOnFailure)
{
    SubsystemCollection collection;
    collection.Add<FailingSubsystem>();
    collection.Add<FakeWindow>();
    collection.Add<FakeInput>();

    EXPECT_FALSE(collection.Initialize(application));

    EXPECT_STREQ(events.CStr(), "+Input +Window +Failing -Window -Input ");
}

TEST_F(SubsystemCollectionTest, FailsOnCircularDependency)
{
    SubsystemCollection collection;
    collection.Add<CycleA>();
    collection.Add<CycleB>();

    EXPECT_FALSE(collection.Initialize(application));

    EXPECT_STREQ(events.CStr(), "");
}

TEST_F(SubsystemCollectionTest, FailsOnMissingDependency)
{
    SubsystemCollection collection;
    collection.Add<FakeViewport>();
    collection.Add<FakeWindow>();

    EXPECT_FALSE(collection.Initialize(application));

    EXPECT_STREQ(events.CStr(), "");
}

TEST(SubsystemRegistrationTest, RegisterMacroAddsDesc)
{
    const auto descs = SubsystemRegistry::GetInstance().GetAll();

    EXPECT_TRUE(std::ranges::any_of(descs, [](const SubsystemDesc* desc)
    {
        return desc->id == TypeId::Of<RegisteredSubsystem>();
    }));
}
