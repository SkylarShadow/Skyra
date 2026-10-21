// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UObject/Object.h"

#include "SkyraPawnDataFragment.generated.h"

/**
 * Immutable, inline configuration module owned by a pawn data asset.
 * Fragments must not retain per-pawn runtime state.
 */
UCLASS(Abstract, BlueprintType, DefaultToInstanced, EditInlineNew)
class SKYRAGAME_API USkyraPawnDataFragment : public UObject
{
	GENERATED_BODY()
};
