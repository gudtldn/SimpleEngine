#pragma once

#include "SimpleEditor/Asset/Pipeline/Factories/IPipelineFactory.h"


namespace se { class AssetSubsystem; }

namespace se::editor
{
/**
 * PipelineMaterialNode를 MaterialInstance 에셋으로 변환하는 Factory
 */
class SE_EDITOR_API MaterialInstanceFactory : public IPipelineFactory
{
public:
    explicit MaterialInstanceFactory(const AssetSubsystem& in_asset_subsystem);

    [[nodiscard]] virtual TypeId GetAssetType() const override;
    [[nodiscard]] virtual bool CanCreateAsset(const PipelineBaseNode* node) const override;

    virtual std::shared_ptr<AssetBase> CreateAsset(
        PipelineBaseNode* node,
        const PipelineImportContext& context
    ) override;

private:
    const AssetSubsystem& asset_subsystem;
};
} // namespace se::editor
