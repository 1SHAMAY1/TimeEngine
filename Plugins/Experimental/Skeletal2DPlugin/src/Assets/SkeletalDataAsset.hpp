#pragma once

#include "../Core/AnimationTrack.hpp"
#include "../Core/BoneHierarchy.hpp"
#include "../Core/IKConstraint.hpp"
#include "../Core/SkinTable.hpp"
#include "Asset.hpp"

TE_CLASS()
class SkeletalDataAsset : public Asset
{
public:
    GENERATED_BODY(SkeletalDataAsset)

    SkeletalDataAsset();
    virtual ~SkeletalDataAsset() = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".teskeleton"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Plugins/Experimental/Skeletal2DPlugin/Resources/Icons/PluginIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    // Rig Data
    BoneHierarchy &GetHierarchy() { return m_Hierarchy; }
    const BoneHierarchy &GetHierarchy() const { return m_Hierarchy; }
    void SetHierarchy(const BoneHierarchy &hierarchy) { m_Hierarchy = hierarchy; }

    // Skins
    SkinData &GetDefaultSkin() { return m_DefaultSkin; }
    const SkinData &GetDefaultSkin() const { return m_DefaultSkin; }
    void SetDefaultSkin(const SkinData &skin) { m_DefaultSkin = skin; }

    // IK Constraints (Any-Bone FABRIK + FK/IK Mix)
    TEArray<IKConstraint> &GetIKConstraints() { return m_IKConstraints; }
    const TEArray<IKConstraint> &GetIKConstraints() const { return m_IKConstraints; }
    void SetIKConstraints(const TEArray<IKConstraint> &constraints) { m_IKConstraints = constraints; }

    // Bone Sockets
    TEArray<BoneSocketDef> &GetSockets() { return m_Sockets; }
    const TEArray<BoneSocketDef> &GetSockets() const { return m_Sockets; }
    void SetSockets(const TEArray<BoneSocketDef> &sockets) { m_Sockets = sockets; }

    // Animations
    void AddAnimation(const TEString &name, TERef<AnimationClip> clip);
    bool RemoveAnimation(const TEString &name);
    TERef<AnimationClip> GetAnimation(const TEString &name) const;
    TEMap<TEString, TERef<AnimationClip>> &GetAnimationsMutable() { return m_Animations; }
    const TEMap<TEString, TERef<AnimationClip>> &GetAnimations() const { return m_Animations; }

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }
    const TEString &GetSourcePath() const { return m_SourcePath; }
    void SetSourcePath(const TEString &path) { m_SourcePath = path; }

    static TEString BuildDefaultTemplateJson(const TEString &name);

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewSkeleton";
    TEString m_SourcePath;
    TEString m_AssetTypeName = "SkeletalData";
    TEString m_Description = "TimeEngine Native 2D Skeletal Animation & Rig (.teskeleton)";

    BoneHierarchy m_Hierarchy;
    SkinData m_DefaultSkin;
    TEArray<IKConstraint> m_IKConstraints;
    TEArray<BoneSocketDef> m_Sockets;
    TEMap<TEString, TERef<AnimationClip>> m_Animations;
};
