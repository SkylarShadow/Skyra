// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

enum class ESkyraChangedFileType : uint8
{
	Added,
	Modified,
	Deleted,
	Renamed,
};

/** Version-control-neutral description of one changed file. */
struct FSkyraChangedFile
{
	/** Repository-relative path, or a Perforce depot path for legacy P4 queries. */
	FString Path;

	/** Absolute local path when the provider can resolve one. */
	FString LocalPath;

	/** Previous path for a rename. */
	FString PreviousPath;
	FString PreviousLocalPath;

	ESkyraChangedFileType Type = ESkyraChangedFileType::Modified;

	/** Keeps the legacy Perforce depot-path conversion behavior isolated. */
	bool bIsPerforceDepotPath = false;
};

struct FSkyraChangedFileProviderOptions
{
	FString WorkingDirectory;
	FString BaseRevision;
	FString PerforceCommand;
	FString PerforceWorkspace;
};

class ISkyraChangedFileProvider
{
public:
	virtual ~ISkyraChangedFileProvider() = default;

	virtual const TCHAR* GetName() const = 0;
	virtual bool CollectChangedFiles(
		const FSkyraChangedFileProviderOptions& Options,
		TArray<FSkyraChangedFile>& OutChangedFiles,
		FString& OutError) const = 0;
};

TUniquePtr<ISkyraChangedFileProvider> CreateSkyraChangedFileProvider(const FString& SourceControlName);

/** Detect Git or SVN from a working directory. Returns an empty string if neither is detected. */
FString DetectSkyraSourceControl(const FString& WorkingDirectory);

namespace SkyraChangedFileProviderUtils
{
	bool RunProcess(
		const FString& Executable,
		const FString& Arguments,
		const FString& WorkingDirectory,
		TArray<FString>& OutLines,
		int32& OutReturnCode,
		FString& OutError);

	FString QuoteArgument(const FString& Argument);
	FString MakeAbsolutePath(const FString& RootDirectory, const FString& Path);
}
