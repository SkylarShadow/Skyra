// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkyraPawnData.h"

#include "SkyraPawnDataFragment.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(SkyraPawnData)

USkyraPawnData::USkyraPawnData(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PawnClass = nullptr;
	InputConfig = nullptr;
	DefaultCameraMode = nullptr;
}

const USkyraPawnDataFragment* USkyraPawnData::FindFragmentByClass(TSubclassOf<USkyraPawnDataFragment> FragmentClass) const
{
	if (FragmentClass != nullptr)
	{
		for (const USkyraPawnDataFragment* Fragment : Fragments)
		{
			if (Fragment && Fragment->IsA(FragmentClass))
			{
				return Fragment;
			}
		}
	}

	return nullptr;
}

