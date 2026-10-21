// Copyright Epic Games, Inc. All Rights Reserved.

#include "ChangedFileProvider.h"

#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSkyraPerforceChangedFiles, Log, Log);

namespace
{
	class FPerforceChangedFileProvider final : public ISkyraChangedFileProvider
	{
	public:
		virtual const TCHAR* GetName() const override
		{
			return TEXT("Perforce");
		}

		virtual bool CollectChangedFiles(
			const FSkyraChangedFileProviderOptions& Options,
			TArray<FSkyraChangedFile>& OutChangedFiles,
			FString& OutError) const override
		{
			TArray<FString> Results;
			int32 ReturnCode = -1;
			if (!SkyraChangedFileProviderUtils::RunProcess(
				TEXT("p4.exe"), Options.PerforceCommand, Options.WorkingDirectory, Results, ReturnCode, OutError))
			{
				return false;
			}

			if (ReturnCode != 0)
			{
				OutError = FString::Printf(TEXT("p4 returned non-zero return code %d"), ReturnCode);
				return false;
			}

			for (const FString& Result : Results)
			{
				FString DepotPath;
				FString ExtraInfoAfterPound;
				if (!Result.Split(TEXT("#"), &DepotPath, &ExtraInfoAfterPound))
				{
					continue;
				}

				FSkyraChangedFile& ChangedFile = OutChangedFiles.AddDefaulted_GetRef();
				ChangedFile.Path = MoveTemp(DepotPath);
				ChangedFile.bIsPerforceDepotPath = true;
				ChangedFile.Type = ExtraInfoAfterPound.Contains(TEXT("delete"))
					? ESkyraChangedFileType::Deleted
					: ExtraInfoAfterPound.Contains(TEXT("add"))
						? ESkyraChangedFileType::Added
						: ESkyraChangedFileType::Modified;

				// Preserve the old behavior: only headers need a p4 where lookup.
				if (ChangedFile.Path.EndsWith(TEXT(".h")) && !Options.PerforceWorkspace.IsEmpty())
				{
					TArray<FString> WhereResults;
					int32 WhereReturnCode = -1;
					FString WhereError;
					const FString WhereArguments = FString::Printf(
						TEXT("-ztag -c%s where %s"), *Options.PerforceWorkspace, *ChangedFile.Path);
					if (SkyraChangedFileProviderUtils::RunProcess(
						TEXT("p4.exe"), WhereArguments, Options.WorkingDirectory, WhereResults, WhereReturnCode, WhereError) &&
						WhereResults.Num() >= 3)
					{
						ChangedFile.LocalPath = WhereResults[2];
						ChangedFile.LocalPath.RemoveFromStart(TEXT("... path "));
						FPaths::NormalizeFilename(ChangedFile.LocalPath);
					}
					else
					{
						UE_LOG(LogSkyraPerforceChangedFiles, Warning,
							TEXT("p4 'where' did not resolve '%s'; header-dependent assets will not be added."),
							*ChangedFile.Path);
					}
				}
			}

			return true;
		}
	};
}

TUniquePtr<ISkyraChangedFileProvider> CreatePerforceChangedFileProvider()
{
	return MakeUnique<FPerforceChangedFileProvider>();
}
