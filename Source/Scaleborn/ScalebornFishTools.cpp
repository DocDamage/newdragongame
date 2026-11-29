#include "ScalebornFishTools.h"

#include "Animation/Skeleton.h"

int32 UScalebornFishTools::SetFishRetargeting(USkeleton* Skeleton, FName RootBone)
{
#if WITH_EDITOR
	if (!Skeleton)
	{
		return 0;
	}
	Skeleton->Modify();
	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	int32 N = 0;
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		const bool bRoot = Ref.GetBoneName(i) == RootBone || i == 0;
		Skeleton->SetBoneTranslationRetargetingMode(i, bRoot ? EBoneTranslationRetargetingMode::AnimationScaled : EBoneTranslationRetargetingMode::Skeleton, false);
		++N;
	}
	Skeleton->MarkPackageDirty();
	return N;
#else
	return 0;
#endif
}
