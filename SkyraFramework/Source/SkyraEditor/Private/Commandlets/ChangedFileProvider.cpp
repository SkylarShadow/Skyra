// Copyright Epic Games, Inc. All Rights Reserved.

#include "ChangedFileProvider.h"

#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

TUniquePtr<ISkyraChangedFileProvider> CreatePerforceChangedFileProvider();
TUniquePtr<ISkyraChangedFileProvider> CreateGitChangedFileProvider();
TUniquePtr<ISkyraChangedFileProvider> CreateSvnChangedFileProvider();

namespace SkyraChangedFileProviderUtils
{
	bool RunProcess(
		const FString& Executable,
		const FString& Arguments,
		const FString& WorkingDirectory,
		TArray<FString>& OutLines,
		int32& OutReturnCode,
		FString& OutError)
	{
		void* PipeRead = nullptr;
		void* PipeWrite = nullptr;
		if (!FPlatformProcess::CreatePipe(PipeRead, PipeWrite))
		{
			OutError = FString::Printf(TEXT("Failed to create a pipe for %s."), *Executable);
			OutReturnCode = -1;
			return false;
		}

		FString Output;
		const TCHAR* WorkingDirectoryPtr = WorkingDirectory.IsEmpty() ? nullptr : *WorkingDirectory;
		FProcHandle ProcessHandle = FPlatformProcess::CreateProc(
			*Executable,
			*Arguments,
			false,
			true,
			true,
			nullptr,
			0,
			WorkingDirectoryPtr,
			PipeWrite);

		if (!ProcessHandle.IsValid())
		{
			FPlatformProcess::ClosePipe(PipeRead, PipeWrite);
			OutError = FString::Printf(TEXT("Failed to launch %s."), *Executable);
			OutReturnCode = -1;
			return false;
		}

		while (FPlatformProcess::IsProcRunning(ProcessHandle))
		{
			Output += FPlatformProcess::ReadPipe(PipeRead);
			FPlatformProcess::Sleep(0.1f);
		}

		Output += FPlatformProcess::ReadPipe(PipeRead);
		FPlatformProcess::GetProcReturnCode(ProcessHandle, &OutReturnCode);
		FPlatformProcess::CloseProc(ProcessHandle);
		FPlatformProcess::ClosePipe(PipeRead, PipeWrite);
		Output.ParseIntoArrayLines(OutLines, false);
		return true;
	}

	FString QuoteArgument(const FString& Argument)
	{
		FString Escaped = Argument;
		Escaped.ReplaceInline(TEXT("\""), TEXT("\\\""));
		return FString::Printf(TEXT("\"%s\""), *Escaped);
	}

	FString MakeAbsolutePath(const FString& RootDirectory, const FString& Path)
	{
		FString Result = FPaths::IsRelative(Path)
			? FPaths::ConvertRelativePathToFull(RootDirectory, Path)
			: FPaths::ConvertRelativePathToFull(Path);
		FPaths::NormalizeFilename(Result);
		return Result;
	}
}

TUniquePtr<ISkyraChangedFileProvider> CreateSkyraChangedFileProvider(const FString& SourceControlName)
{
	if (SourceControlName.Equals(TEXT("Perforce"), ESearchCase::IgnoreCase) ||
		SourceControlName.Equals(TEXT("P4"), ESearchCase::IgnoreCase))
	{
		return CreatePerforceChangedFileProvider();
	}

	if (SourceControlName.Equals(TEXT("Git"), ESearchCase::IgnoreCase))
	{
		return CreateGitChangedFileProvider();
	}

	if (SourceControlName.Equals(TEXT("Svn"), ESearchCase::IgnoreCase) ||
		SourceControlName.Equals(TEXT("Subversion"), ESearchCase::IgnoreCase))
	{
		return CreateSvnChangedFileProvider();
	}

	return nullptr;
}

FString DetectSkyraSourceControl(const FString& WorkingDirectory)
{
	TArray<FString> Lines;
	int32 ReturnCode = -1;
	FString Error;
	if (SkyraChangedFileProviderUtils::RunProcess(
		TEXT("git.exe"), TEXT("rev-parse --is-inside-work-tree"), WorkingDirectory, Lines, ReturnCode, Error) &&
		ReturnCode == 0 && Lines.ContainsByPredicate([](const FString& Line) { return Line.Equals(TEXT("true"), ESearchCase::IgnoreCase); }))
	{
		return TEXT("Git");
	}

	Lines.Reset();
	ReturnCode = -1;
	Error.Reset();
	if (SkyraChangedFileProviderUtils::RunProcess(
		TEXT("svn.exe"), TEXT("info --show-item wc-root"), WorkingDirectory, Lines, ReturnCode, Error) &&
		ReturnCode == 0 && Lines.Num() > 0 && !Lines[0].IsEmpty())
	{
		return TEXT("Svn");
	}

	return FString();
}
