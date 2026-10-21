// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class IAssetRegistry;
struct FSkyraChangedFile;

/** Converts provider-neutral changed files into the inputs consumed by UEditorValidator. */
void AppendSkyraChangedFilesForValidation(
	IAssetRegistry& AssetRegistry,
	const TArray<FSkyraChangedFile>& ChangedFiles,
	TArray<FString>& OutChangedPackageNames,
	TArray<FString>& OutDeletedPackageNames,
	TArray<FString>& OutChangedCode,
	TArray<FString>& OutChangedOtherFiles);
