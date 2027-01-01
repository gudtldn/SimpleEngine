#pragma once

#include "SimpleEngine/Core/FileSystem/VFS.h"
#include "SimpleEngine/Core/FileSystem/FileSystem.h"

#include "gtest/gtest.h"


// 테스트에 필요한 VFS 경로를 마운트하는 Environment
class EngineTestEnvironment : public ::testing::Environment
{
public:
    virtual void SetUp() override
    {
        // 모든 테스트가 실행되기 전에 딱 한 번 호출됩니다.
        se::VFS::Get().Mount("Config", se::fs::Absolute("Config"));
    }

    virtual void TearDown() override
    {
        // 모든 테스트가 끝난 후에 딱 한 번 호출됩니다.
        se::VFS::Get().Unmount("Config");
    }
};
