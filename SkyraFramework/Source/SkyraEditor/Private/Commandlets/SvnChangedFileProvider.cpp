// Copyright Epic Games, Inc. All Rights Reserved.

#include "ChangedFileProvider.h"

#include "Misc/Paths.h"

namespace
{
	ESkyraChangedFileType GetSvnChangeType(const TCHAR Status)
	{
		if (Status == TEXT('D') || Status == TEXT('!'))
		{
			return ESkyraChangedFileType::Deleted;
		}
		if (Status == TEXT('A') || Status == TEXT('?'))
		{
			return ESkyraChangedFileType::Added;
		}
		return ESkyraChangedFileType::Modified;
	}

	void ParseSvnResults(
		const FString& WorkingDirectory,
		const TArray<FString>& Results,
		const bool bStatusOutput,
		const bool bOnlyUnversioned,
		TArray<FSkyraChangedFile>& OutChangedFiles)
	{
		for (const FString& Result : Results)
		{
			if (Result.IsEmpty())
			{
				continue;
			}

			const TCHAR Status = Result[0];
			if (bOnlyUnversioned && Status != TEXT('?'))
			{
				continue;
			}
			if (Status == TEXT(' ') || Status == TEXT('X'))
			{
				continue;
			}

			FString Path;
			if (bStatusOutput)
			{
				if (Result.Len() <= 8)
				{
					continue;
				}
				Path = Result.Mid(8);
			}
			else
			{
				Path = Result.Mid(1).TrimStart();
			}

			if (Path.IsEmpty())
			{
				continue;
			}

			FSkyraChangedFile& ChangedFile = OutChangedFiles.AddDefaulted_GetRef();
			ChangedFile.Path = Path;
			ChangedFile.LocalPath = SkyraChangedFileProviderUtils::MakeAbsolutePath(WorkingDirectory, Path);
			ChangedFile.Type = GetSvnChangeType(Status);
		}
	}

	class FSvnChangedFileProvider final : public ISkyraChangedFileProvider
	{
	public:
		virtual const TCHAR* GetName() const override
		{
			return TEXT("Svn");
		}

		virtual bool CollectChangedFiles(
			const FSkyraChangedFileProviderOptions& Options,
			TArray<FSkyraChangedFile>& OutChangedFiles,
			FString& OutError) const override
		{
			TArray<FString> Results;
			int32 ReturnCode = -1;
			const bool bHasBaseRevision = !Options.BaseRevision.IsEmpty();
			const FString Arguments = bHasBaseRevision
				? FString::Printf(TEXT("diff --summarize -r %s:WORKING -- ."),
					*SkyraChangedFileProviderUtils::QuoteArgument(Options.BaseRevision))
				: TEXT("status --ignore-externals .");

			if (!SkyraChangedFileProviderUtils::RunProcess(
				TEXT("svn.exe"), Arguments, Options.WorkingDirectory, Results, ReturnCode, OutError) || ReturnCode != 0)
			{
				if (OutError.IsEmpty())
				{
					OutError = FString::Printf(TEXT("svn returned non-zero return code %d"), ReturnCode);
				}
				return false;
			}

			ParseSvnResults(Options.WorkingDirectory, Results, !bHasBaseRevision, false, OutChangedFiles);

			if (bHasBaseRevision)
			{
				// svn diff does not include unversioned files.
				TArray<FString> StatusResults;
				FString StatusError;
				int32 StatusReturnCode = -1;
				if (!SkyraChangedFileProviderUtils::RunProcess(
					TEXT("svn.exe"), TEXT("status --ignore-externals ."), Options.WorkingDirectory,
					StatusResults, StatusReturnCode, StatusError) || StatusReturnCode != 0)
				{
					OutError = StatusError.IsEmpty()
						? FString::Printf(TEXT("svn status returned non-zero return code %d"), StatusReturnCode)
						: MoveTemp(StatusError);
					return false;
				}
				ParseSvnResults(Options.WorkingDirectory, StatusResults, true, true, OutChangedFiles);
			}

			return true;
		}
	};
}

TUniquePtr<ISkyraChangedFileProvider> CreateSvnChangedFileProvider()
{
	return MakeUnique<FSvnChangedFileProvider>();
}
