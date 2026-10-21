// Copyright Epic Games, Inc. All Rights Reserved.

#include "ChangedFileProvider.h"

#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	FString UnquoteGitPath(const FString& Path)
	{
		if (!Path.StartsWith(TEXT("\"")))
		{
			return Path;
		}

		FString UnquotedPath;
		return FParse::QuotedString(*Path, UnquotedPath) ? UnquotedPath : Path;
	}

	ESkyraChangedFileType GetGitChangeType(const TCHAR IndexStatus, const TCHAR WorkTreeStatus)
	{
		if (IndexStatus == TEXT('D') || WorkTreeStatus == TEXT('D'))
		{
			return ESkyraChangedFileType::Deleted;
		}
		if (IndexStatus == TEXT('R') || WorkTreeStatus == TEXT('R'))
		{
			return ESkyraChangedFileType::Renamed;
		}
		if (IndexStatus == TEXT('A') || WorkTreeStatus == TEXT('A') || IndexStatus == TEXT('?'))
		{
			return ESkyraChangedFileType::Added;
		}
		return ESkyraChangedFileType::Modified;
	}

	void AddGitChangedFile(
		const FString& RepositoryRoot,
		const FString& Path,
		const ESkyraChangedFileType Type,
		TArray<FSkyraChangedFile>& OutChangedFiles,
		const FString& PreviousPath = FString())
	{
		FSkyraChangedFile& ChangedFile = OutChangedFiles.AddDefaulted_GetRef();
		ChangedFile.Path = UnquoteGitPath(Path);
		ChangedFile.LocalPath = SkyraChangedFileProviderUtils::MakeAbsolutePath(RepositoryRoot, ChangedFile.Path);
		ChangedFile.PreviousPath = UnquoteGitPath(PreviousPath);
		if (!ChangedFile.PreviousPath.IsEmpty())
		{
			ChangedFile.PreviousLocalPath = SkyraChangedFileProviderUtils::MakeAbsolutePath(RepositoryRoot, ChangedFile.PreviousPath);
		}
		ChangedFile.Type = Type;
	}

	class FGitChangedFileProvider final : public ISkyraChangedFileProvider
	{
	public:
		virtual const TCHAR* GetName() const override
		{
			return TEXT("Git");
		}

		virtual bool CollectChangedFiles(
			const FSkyraChangedFileProviderOptions& Options,
			TArray<FSkyraChangedFile>& OutChangedFiles,
			FString& OutError) const override
		{
			TArray<FString> RootLines;
			int32 ReturnCode = -1;
			if (!SkyraChangedFileProviderUtils::RunProcess(
				TEXT("git.exe"), TEXT("rev-parse --show-toplevel"), Options.WorkingDirectory, RootLines, ReturnCode, OutError) ||
				ReturnCode != 0 || RootLines.Num() == 0)
			{
				if (OutError.IsEmpty())
				{
					OutError = TEXT("Unable to locate the Git repository root.");
				}
				return false;
			}

			FString RepositoryRoot = RootLines[0];
			FPaths::NormalizeDirectoryName(RepositoryRoot);

			TArray<FString> Results;
			ReturnCode = -1;
			const bool bHasBaseRevision = !Options.BaseRevision.IsEmpty();
			const FString Arguments = bHasBaseRevision
				? FString::Printf(TEXT("-c core.quotepath=false diff --name-status --find-renames %s --"),
					*SkyraChangedFileProviderUtils::QuoteArgument(Options.BaseRevision))
				: TEXT("-c core.quotepath=false status --porcelain=v1 --untracked-files=all");
			if (!SkyraChangedFileProviderUtils::RunProcess(
				TEXT("git.exe"), Arguments, RepositoryRoot, Results, ReturnCode, OutError) || ReturnCode != 0)
			{
				if (OutError.IsEmpty())
				{
					OutError = FString::Printf(TEXT("git returned non-zero return code %d"), ReturnCode);
				}
				return false;
			}

			if (bHasBaseRevision)
			{
				ParseNameStatus(RepositoryRoot, Results, OutChangedFiles);

				// git diff does not report untracked files, so collect them separately.
				TArray<FString> UntrackedFiles;
				FString UntrackedError;
				int32 UntrackedReturnCode = -1;
				if (!SkyraChangedFileProviderUtils::RunProcess(
					TEXT("git.exe"), TEXT("-c core.quotepath=false ls-files --others --exclude-standard"),
					RepositoryRoot, UntrackedFiles, UntrackedReturnCode, UntrackedError) || UntrackedReturnCode != 0)
				{
					OutError = UntrackedError.IsEmpty()
						? FString::Printf(TEXT("git ls-files returned non-zero return code %d"), UntrackedReturnCode)
						: MoveTemp(UntrackedError);
					return false;
				}
				for (const FString& UntrackedFile : UntrackedFiles)
				{
					AddGitChangedFile(RepositoryRoot, UntrackedFile, ESkyraChangedFileType::Added, OutChangedFiles);
				}
			}
			else
			{
				ParsePorcelainStatus(RepositoryRoot, Results, OutChangedFiles);
			}

			return true;
		}

	private:
		static void ParsePorcelainStatus(
			const FString& RepositoryRoot,
			const TArray<FString>& Results,
			TArray<FSkyraChangedFile>& OutChangedFiles)
		{
			for (const FString& Result : Results)
			{
				if (Result.Len() < 4)
				{
					continue;
				}

				const TCHAR IndexStatus = Result[0];
				const TCHAR WorkTreeStatus = Result[1];
				FString Path = Result.Mid(3);
				FString PreviousPath;
				const ESkyraChangedFileType Type = GetGitChangeType(IndexStatus, WorkTreeStatus);
				if (Type == ESkyraChangedFileType::Renamed)
				{
					FString NewPath;
					if (Path.Split(TEXT(" -> "), &PreviousPath, &NewPath, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
					{
						Path = MoveTemp(NewPath);
					}
				}

				AddGitChangedFile(RepositoryRoot, Path, Type, OutChangedFiles, PreviousPath);
			}
		}

		static void ParseNameStatus(
			const FString& RepositoryRoot,
			const TArray<FString>& Results,
			TArray<FSkyraChangedFile>& OutChangedFiles)
		{
			for (const FString& Result : Results)
			{
				TArray<FString> Fields;
				Result.ParseIntoArray(Fields, TEXT("\t"), false);
				if (Fields.Num() < 2 || Fields[0].IsEmpty())
				{
					continue;
				}

				const TCHAR Status = Fields[0][0];
				if ((Status == TEXT('R') || Status == TEXT('C')) && Fields.Num() >= 3)
				{
					AddGitChangedFile(RepositoryRoot, Fields[2], ESkyraChangedFileType::Renamed, OutChangedFiles, Fields[1]);
				}
				else
				{
					const ESkyraChangedFileType Type = Status == TEXT('D')
						? ESkyraChangedFileType::Deleted
						: Status == TEXT('A')
							? ESkyraChangedFileType::Added
							: ESkyraChangedFileType::Modified;
					AddGitChangedFile(RepositoryRoot, Fields[1], Type, OutChangedFiles);
				}
			}
		}
	};
}

TUniquePtr<ISkyraChangedFileProvider> CreateGitChangedFileProvider()
{
	return MakeUnique<FGitChangedFileProvider>();
}
