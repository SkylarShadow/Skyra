// Copyright Epic Games, Inc. All Rights Reserved.

#include "ContentValidationCommandlet.h"

#include "ChangedFileProvider.h"
#include "ChangedFileValidation.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "DataValidationModule.h"
#include "ISourceControlModule.h"
#include "ISourceControlProvider.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "SourceControlHelpers.h"
#include "Validation/EditorValidator.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ContentValidationCommandlet)

DEFINE_LOG_CATEGORY_STATIC(LogSkyraContentValidation, Log, Log);

class FScopedContentValidationMessageGatherer : public FOutputDevice
{
public:

	FScopedContentValidationMessageGatherer()
		: bAtLeastOneError(false)
	{
		GLog->AddOutputDevice(this);
	}

	~FScopedContentValidationMessageGatherer()
	{
		GLog->RemoveOutputDevice(this);
	}

	virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const class FName& Category) override
	{
		if (Verbosity <= ELogVerbosity::Error)
		{
			bAtLeastOneError = true;
		}
	}

	bool bAtLeastOneError;
};

UContentValidationCommandlet::UContentValidationCommandlet(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

int32 UContentValidationCommandlet::Main(const FString& FullCommandLine)
{
	UE_LOG(LogSkyraContentValidation, Display, TEXT("Running ContentValidationCommandlet commandlet..."));
	
	TArray<FString> Tokens;
	TArray<FString> Switches;
	TMap<FString, FString> Params;
	ParseCommandLine(*FullCommandLine, Tokens, Switches, Params);

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();
	AssetRegistry.SearchAllAssets(true);

	int32 ReturnVal = 0;

	TArray<FString> ChangedPackageNames;
	TArray<FString> DeletedPackageNames;
	TArray<FString> ChangedCode;
	TArray<FString> ChangedOtherFiles;

	auto GetPerforceWorkspace = [&Params](const bool bPreferCommandLine)
	{
		FString Workspace;
		const FString* P4Client = Params.Find(TEXT("P4Client"));
		if (bPreferCommandLine && P4Client && !P4Client->IsEmpty())
		{
			Workspace = *P4Client;
		}

		if (Workspace.IsEmpty())
		{
			const FString& SourceControlSettingsIni = SourceControlHelpers::GetSettingsIni();
			GConfig->GetString(
				TEXT("PerforceSourceControl.PerforceSourceControlSettings"),
				TEXT("Workspace"),
				Workspace,
				SourceControlSettingsIni);
		}

		if (!bPreferCommandLine && Workspace.IsEmpty() && P4Client && !P4Client->IsEmpty())
		{
			Workspace = *P4Client;
		}
		return Workspace;
	};

	auto CollectChangedFiles = [
		&AssetRegistry,
		&ChangedPackageNames,
		&DeletedPackageNames,
		&ChangedCode,
		&ChangedOtherFiles](
			const FString& ProviderName,
			const FSkyraChangedFileProviderOptions& ProviderOptions)
	{
		TUniquePtr<ISkyraChangedFileProvider> Provider = CreateSkyraChangedFileProvider(ProviderName);
		if (!Provider)
		{
			UE_LOG(LogSkyraContentValidation, Error, TEXT("Unsupported source control provider '%s'."), *ProviderName);
			return false;
		}

		TArray<FSkyraChangedFile> ChangedFiles;
		FString Error;
		if (!Provider->CollectChangedFiles(ProviderOptions, ChangedFiles, Error))
		{
			UE_LOG(LogSkyraContentValidation, Error, TEXT("%s change collection failed: %s"), Provider->GetName(), *Error);
			return false;
		}

		AppendSkyraChangedFilesForValidation(
			AssetRegistry,
			ChangedFiles,
			ChangedPackageNames,
			DeletedPackageNames,
			ChangedCode,
			ChangedOtherFiles);
		UE_LOG(LogSkyraContentValidation, Display, TEXT("Collected %d changed files from %s."), ChangedFiles.Num(), Provider->GetName());
		return true;
	};

	const FString WorkingDirectory = Params.Contains(TEXT("SCMRoot"))
		? FPaths::ConvertRelativePathToFull(Params.FindRef(TEXT("SCMRoot")))
		: FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	bool bUsedLegacyPerforceArguments = false;

	FString* P4FilterString = Params.Find(TEXT("P4Filter"));
	if (P4FilterString && !P4FilterString->IsEmpty())
	{
		bUsedLegacyPerforceArguments = true;
		FSkyraChangedFileProviderOptions ProviderOptions;
		ProviderOptions.PerforceCommand = TEXT("files ") + *P4FilterString;
		ProviderOptions.PerforceWorkspace = GetPerforceWorkspace(false);
		if (!CollectChangedFiles(TEXT("Perforce"), ProviderOptions))
		{
			UE_LOG(LogSkyraContentValidation, Display, TEXT("ContentValidation returning 1. Failed to get changed files."));
			ReturnVal = 1;
		}
	}

	FString* P4ChangelistString = Params.Find(TEXT("P4Changelist"));
	if (P4ChangelistString && !P4ChangelistString->IsEmpty())
	{
		bUsedLegacyPerforceArguments = true;
		FSkyraChangedFileProviderOptions ProviderOptions;
		ProviderOptions.PerforceCommand = TEXT("opened -c ") + *P4ChangelistString;
		ProviderOptions.PerforceWorkspace = GetPerforceWorkspace(false);
		if (!CollectChangedFiles(TEXT("Perforce"), ProviderOptions))
		{
			UE_LOG(LogSkyraContentValidation, Display, TEXT("ContentValidation returning 1. Failed to get changed files."));
			ReturnVal = 1;
		}
	}

	bool bP4Opened = Switches.Contains(TEXT("P4Opened"));
	if (bP4Opened)
	{
		bUsedLegacyPerforceArguments = true;
		check(GConfig);
		const FString Workspace = GetPerforceWorkspace(true);

		if (!Workspace.IsEmpty())
		{
			FSkyraChangedFileProviderOptions ProviderOptions;
			ProviderOptions.PerforceCommand = FString::Printf(TEXT("-c%s opened"), *Workspace);
			ProviderOptions.PerforceWorkspace = Workspace;
			if (!CollectChangedFiles(TEXT("Perforce"), ProviderOptions))
			{
				UE_LOG(LogSkyraContentValidation, Display, TEXT("ContentValidation returning 1. Failed to get changed files."));
				ReturnVal = 1;
			}
		}
		else
		{
			UE_LOG(LogSkyraContentValidation, Error, TEXT("P4 workspace was not found when using P4Opened"));
			UE_LOG(LogSkyraContentValidation, Display, TEXT("ContentValidation returning 1. Workspace not found."));
			ReturnVal = 1;
		}
	}

	FString SourceControlName = Params.FindRef(TEXT("SCM"));
	if (!SourceControlName.IsEmpty())
	{
		if (bUsedLegacyPerforceArguments)
		{
			if (!SourceControlName.Equals(TEXT("Perforce"), ESearchCase::IgnoreCase) &&
				!SourceControlName.Equals(TEXT("P4"), ESearchCase::IgnoreCase) &&
				!SourceControlName.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
			{
				UE_LOG(LogSkyraContentValidation, Error,
					TEXT("-SCM=%s cannot be combined with legacy P4 change-selection arguments."), *SourceControlName);
				ReturnVal = 1;
			}
		}
		else
		{
			if (SourceControlName.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
			{
				if (ISourceControlModule::Get().IsEnabled())
				{
					const FString ActiveProviderName = ISourceControlModule::Get().GetProvider().GetName().ToString();
					if (CreateSkyraChangedFileProvider(ActiveProviderName))
					{
						SourceControlName = ActiveProviderName;
					}
				}

				if (SourceControlName.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
				{
					SourceControlName = DetectSkyraSourceControl(WorkingDirectory);
				}
				if (SourceControlName.IsEmpty())
				{
					UE_LOG(LogSkyraContentValidation, Error,
						TEXT("-SCM=Auto could not detect Git or SVN in '%s'."), *WorkingDirectory);
					ReturnVal = 1;
				}
			}

			if (!SourceControlName.IsEmpty())
			{
				FSkyraChangedFileProviderOptions ProviderOptions;
				ProviderOptions.WorkingDirectory = WorkingDirectory;
				ProviderOptions.BaseRevision = Params.FindRef(TEXT("Base"));
				const bool bIsSvn = SourceControlName.Equals(TEXT("Svn"), ESearchCase::IgnoreCase) ||
					SourceControlName.Equals(TEXT("Subversion"), ESearchCase::IgnoreCase);
				if (bIsSvn && Params.Contains(TEXT("BaseRevision")))
				{
					ProviderOptions.BaseRevision = Params.FindRef(TEXT("BaseRevision"));
				}

				if (SourceControlName.Equals(TEXT("Perforce"), ESearchCase::IgnoreCase) ||
					SourceControlName.Equals(TEXT("P4"), ESearchCase::IgnoreCase))
				{
					ProviderOptions.PerforceWorkspace = GetPerforceWorkspace(true);
					if (ProviderOptions.PerforceWorkspace.IsEmpty())
					{
						UE_LOG(LogSkyraContentValidation, Error, TEXT("P4 workspace was not found when using -SCM=Perforce."));
						ReturnVal = 1;
					}
					else
					{
						ProviderOptions.PerforceCommand = FString::Printf(
							TEXT("-c%s opened"), *ProviderOptions.PerforceWorkspace);
					}
				}

				const bool bIsPerforce = SourceControlName.Equals(TEXT("Perforce"), ESearchCase::IgnoreCase) ||
					SourceControlName.Equals(TEXT("P4"), ESearchCase::IgnoreCase);
				if (!bIsPerforce || !ProviderOptions.PerforceCommand.IsEmpty())
				{
					if (!CollectChangedFiles(SourceControlName, ProviderOptions))
					{
						ReturnVal = 1;
					}
				}
			}
		}
	}
	int32 MaxPackagesToLoad = 2000;

	FString* InPathString = Params.Find(TEXT("InPath"));
	if (InPathString && !InPathString->IsEmpty())
	{
		GetAllPackagesInPath(AssetRegistry, *InPathString, ChangedPackageNames);
	}

	FString* OfTypeString = Params.Find(TEXT("OfType"));
	if (OfTypeString && !OfTypeString->IsEmpty())
	{
		const int32 InitialPackages = ChangedPackageNames.Num();
		GetAllPackagesOfType(*OfTypeString, ChangedPackageNames);
		MaxPackagesToLoad += ChangedPackageNames.Num() - InitialPackages;
	}

	FString* SpecificPackagesString = Params.Find(TEXT("Packages"));
	if (SpecificPackagesString && !SpecificPackagesString->IsEmpty())
	{
		TArray<FString> PackagePaths;
		SpecificPackagesString->ParseIntoArray(PackagePaths, TEXT("+"));
		ChangedPackageNames.Append(PackagePaths);
	}

	// We will be flushing shader compile as we load materials, so don't let other shader warnings be attributed incorrectly to the package that is loading.
	if (GShaderCompilingManager)
	{
		GShaderCompilingManager->FinishAllCompilation();
	}

	FString* InMaxPackagesToLoadString = Params.Find(TEXT("MaxPackagesToLoad"));
	if (InMaxPackagesToLoadString)
	{
		MaxPackagesToLoad = FCString::Atoi(**InMaxPackagesToLoadString);
	}

	TArray<FString> AllWarningsAndErrors;
	if (!UEditorValidator::ValidatePackages(
		ChangedPackageNames,
		DeletedPackageNames,
		MaxPackagesToLoad,
		AllWarningsAndErrors,
		EDataValidationUsecase::Commandlet))
	{
		ReturnVal = 1;
	}

	if (!UEditorValidator::ValidateProjectSettings())
	{
		ReturnVal = 1;
	}

	return ReturnVal;
}

void UContentValidationCommandlet::GetAllPackagesInPath(IAssetRegistry& AssetRegistry, const FString& InPathString, TArray<FString>& OutPackageNames) const
{
	TArray<FString> Paths;
	InPathString.ParseIntoArray(Paths, TEXT("+"));

	FARFilter Filter;
	Filter.bRecursivePaths = true;
	Filter.bIncludeOnlyOnDiskAssets = true;

	for (const FString& Path : Paths)
	{
		Filter.PackagePaths.Add(FName(*Path));
	}

	TArray<FAssetData> AssetsInPaths;
	if (AssetRegistry.GetAssets(Filter, AssetsInPaths))
	{
		for (const FAssetData& AssetData : AssetsInPaths)
		{
			OutPackageNames.Add(AssetData.PackageName.ToString());
		}
	}
}

void UContentValidationCommandlet::GetAllPackagesOfType(const FString& OfTypeString, TArray<FString>& OutPackageNames) const
{
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FString> Types;
	OfTypeString.ParseIntoArray(Types, TEXT("+"));

	FARFilter Filter;
	Filter.bRecursivePaths = true;
	Filter.bIncludeOnlyOnDiskAssets = true;

	for (const FString& Type : Types)
	{
		FTopLevelAssetPath TypePathName = UClass::TryConvertShortTypeNameToPathName<UStruct>(Type, ELogVerbosity::Error, TEXT("UContentValidationCommandlet"));
		if (TypePathName.IsNull())
		{
			UE_LOG(LogSkyraContentValidation, Error, TEXT("Failed to convert short class name \"%s\" to path name. Please use class path names."), *Type);
		}
		else
		{
			Filter.ClassPaths.Add(TypePathName);
		}
	}

	TArray<FAssetData> AssetsOfType;
	if (AssetRegistry.GetAssets(Filter, AssetsOfType))
	{
		for (const FAssetData& AssetData : AssetsOfType)
		{
			OutPackageNames.Add(AssetData.PackageName.ToString());
		}
	}
}

