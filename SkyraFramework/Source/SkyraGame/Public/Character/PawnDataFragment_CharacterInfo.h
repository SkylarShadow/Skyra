// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Character/SkyraPawnDataFragment.h"
#include "Styling/SlateBrush.h"

#include "PawnDataFragment_CharacterInfo.generated.h"

/**
 * Presentation data for displaying a pawn in character selection and UI.
 */
UCLASS(BlueprintType)
class SKYRAGAME_API UPawnDataFragment_CharacterInfo : public USkyraPawnDataFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FSlateBrush Avatar;
};
