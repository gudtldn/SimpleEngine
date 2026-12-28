#include "gtest/gtest.h"

#include "SimpleEngine/App/Application.h"
#include "SimpleEngine/Core/Concurrency/AsyncFileIO.h"
#include "SimpleEngine/Core/Concurrency/JobSystem.h"

using namespace se;


TEST(ApplicationTest, RequestQuitHasNoError)
{
    Application application;
    EXPECT_FALSE(application.IsQuitRequested());

    application.RequestQuit();

    EXPECT_TRUE(application.IsQuitRequested());
    EXPECT_FALSE(application.HasError());
}

TEST(ApplicationTest, RequestErrorQuitHasError)
{
    Application application;

    application.RequestErrorQuit();

    EXPECT_TRUE(application.IsQuitRequested());
    EXPECT_TRUE(application.HasError());
}

TEST(ApplicationTest, RequestQuitKeepsError)
{
    Application application;
    application.RequestErrorQuit();

    application.RequestQuit();

    EXPECT_TRUE(application.HasError());
}

TEST(ApplicationTest, InitializeFailsWithInvalidProjectFile)
{
    if constexpr (SE_BUILD_RELEASE)
    {
        GTEST_SKIP() << "Release builds ignore the project file";
    }

    Application application;

    EXPECT_FALSE(application.Initialize({ .app_name = "UnitTest", .project_file = Path("NoSuchProject.seproject") }));

    EXPECT_FALSE(JobSystem::IsInitialized());
    EXPECT_FALSE(AsyncFileIO::IsInitialized());
}

TEST(ApplicationTest, QuitsAfterInitialize)
{
    Application application;
    ASSERT_TRUE(application.Initialize({ .app_name = "UnitTest", .project_file = Path(SE_TEST_SOURCE_DIR) / "SimpleEngine.seproject" }));

    application.Tick();

    SDL_Event event{};
    event.type = SDL_EVENT_QUIT;
    application.HandleEvent(event);

    EXPECT_TRUE(application.IsQuitRequested());
    EXPECT_FALSE(application.HasError());

    application.Release();

    EXPECT_FALSE(JobSystem::IsInitialized());
    EXPECT_FALSE(AsyncFileIO::IsInitialized());
}
