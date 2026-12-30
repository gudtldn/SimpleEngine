#pragma once

#include "SimpleEditor/EditorCommon.h"
#include "SimpleEngine/App/Legacy/Application.h"


namespace se::editor
{
class [[deprecated("Use se::Application and se::Run instead.")]] SE_EDITOR_API EditorApplication : public se::LegacyApplication
{
public:
    EditorApplication();

    virtual void Startup(const Optional<Path>& project_file) override;

protected:
    virtual bool PostInitialize() override;
    // virtual void PreRelease() override;
    // virtual void Update(f32 delta_time) override;

    virtual void Render() override;
};
} // namespace se::editor
