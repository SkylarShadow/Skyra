// Copyright Epic Games, Inc. All Rights Reserved.

#include "ChangedFileValidation.h"

#include "ChangedFileProvider.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Validation/EditorValidator.h"

namespace
{
	bool IsAssetPath(const FString& Path)
	{
		return Path.EndsWith(TEXT(".uasset"), ESearchCase::IgnoreCase) ||
			Path.EndsWith(TEXT(".umap"), ESearchCase::IgnoreCase);
	}

	FString GetLegacyPerforcePackageName(const FString& DepotPath)
	{
		FString FullPackageName;

		// Keep the original SkyraGame depot layout conversion unchanged for P4 compatibility.
		FString PostContentPath;
		if (DepotPath.Split(TEXT("SkyraGame/Content/"), nullptr, &PostContentPath) && !PostContentPath.IsEmpty())
		{
			const FString PostContentPathWithoutExtension = FPaths::GetBaseFilename(PostContentPath, false);
			const FString PackageNameToTest = TEXT("/Game/") + PostContentPathWithoutExtension;
			if (!UEditorValidator::IsInUncookedFolder(PackageNameToTest))
			{
				FullPackageName = PackageNameToTest;
			}
		}

		if (!FullPackageName.IsEmpty())
		{
			return FullPackageName;
		}

		FString PostPluginsPath;
		if (!DepotPath.Split(TEXT("SkyraGame/Plugins/"), nullptr, &PostPluginsPath))
		{
			return FString();
		}

		const int32 ContentFolderIndex = PostPluginsPath.Find(TEXT("/Content/"));
		if (ContentFolderIndex == INDEX_NONE)
		{
			return FString();
		}

		int32 PluginFolderIndex = PostPluginsPath.Find(
			TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromEnd, ContentFolderIndex - 1);
		PluginFolderIndex = PluginFolderIndex == INDEX_NONE ? 0 : PluginFolderIndex + 1;

		const int32 PostContentFolderIndex = ContentFolderIndex + FCString::Strlen(TEXT("/Content/"));
		PostContentPath = PostPluginsPath.RightChop(PostContentFolderIndex);
		const FString PluginName = PostPluginsPath.Mid(PluginFolderIndex, ContentFolderIndex - PluginFolderIndex);
		if (PostContentPath.IsEmpty() || PluginName.IsEmpty())
		{
			return FString();
		}

		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(PluginName);
		if (Plugin.IsValid() && Plugin->IsEnabled())
		{
			const FString PostContentPathWithoutExtension = FPaths::GetBaseFilename(PostContentPath, false);
			return FString::Printf(TEXT("/%s/%s"), *PluginName, *PostContentPathWithoutExtension);
		}

		return FString();
	}

	FString GetPackageName(const FSkyraChangedFile& ChangedFile)
	{
		if (ChangedFile.bIsPerforceDepotPath)
		{
			return GetLegacyPerforcePackageName(ChangedFile.Path);
		}

		FString PackageName;
		if (!ChangedFile.LocalPath.IsEmpty() &&
			FPackageName::TryConvertFilenameToLongPackageName(ChangedFile.LocalPath, PackageName) &&
			!UEditorValidator::IsInUncookedFolder(PackageName))
		{
			return PackageName;
		}

		return FString();
	}

	void AppendSingleChangedFile(
		IAssetRegistry& AssetRegistry,
		const FSkyraChangedFile& ChangedFile,
		TArray<FString>& OutChangedPackageNames,
		TArray<FString>& OutDeletedPackageNames,
		TArray<FString>& OutChangedCode,
		TArray<FString>& OutChangedOtherFiles)
	{
		if (IsAssetPath(ChangedFile.Path))
		{
			const FString PackageName = GetPackageName(ChangedFile);
			if (!PackageName.IsEmpty())
			{
				if (ChangedFile.Type == ESkyraChangedFileType::Deleted)
				{
					OutDeletedPackageNames.AddUnique(PackageName);
				}
				else
				{
					OutChangedPackageNames.AddUnique(PackageName);
				}
			}
			return;
		}

		FString ValidationPath = ChangedFile.Path;
		if (ChangedFile.bIsPerforceDepotPath)
		{
			FString PostSkyraGamePath;
			if (!ChangedFile.Path.Split(TEXT("/SkyraGame/"), nullptr, &PostSkyraGamePath))
			{
				return;
			}
			ValidationPath = MoveTemp(PostSkyraGamePath);
		}

		if (ChangedFile.Path.EndsWith(TEXT(".cpp"), ESearchCase::IgnoreCase))
		{
			OutChangedCode.Add(ValidationPath);
		}
		else if (ChangedFile.Path.EndsWith(TEXT(".h"), ESearchCase::IgnoreCase))
		{
			OutChangedCode.Add(ValidationPath);
			if (!ChangedFile.LocalPath.IsEmpty())
			{
				UEditorValidator::GetChangedAssetsForCode(AssetRegistry, ChangedFile.LocalPath, OutChangedPackageNames);
			}
		}
		else
		{
			OutChangedOtherFiles.Add(ValidationPath);
		}
	}
}

void AppendSkyraChangedFilesForValidation(
	IAssetRegistry& AssetRegistry,
	const TArray<FSkyraChangedFile>& ChangedFiles,
	TArray<FString>& OutChangedPackageNames,
	TArray<FString>& OutDeletedPackageNames,
	TArray<FString>& OutChangedCode,
	TArray<FString>& OutChangedOtherFiles)
{
	for (const FSkyraChangedFile& ChangedFile : ChangedFiles)
	{
		if (ChangedFile.Type == ESkyraChangedFileType::Renamed && !ChangedFile.PreviousPath.IsEmpty())
		{
			FSkyraChangedFile DeletedFile = ChangedFile;
			DeletedFile.Path = ChangedFile.PreviousPath;
			DeletedFile.LocalPath = ChangedFile.PreviousLocalPath;
			DeletedFile.Type = ESkyraChangedFileType::Deleted;
			AppendSingleChangedFile(
				AssetRegistry, DeletedFile, OutChangedPackageNames, OutDeletedPackageNames,
				OutChangedCode, OutChangedOtherFiles);
		}

		AppendSingleChangedFile(
			AssetRegistry, ChangedFile, OutChangedPackageNames, OutDeletedPackageNames,
			OutChangedCode, OutChangedOtherFiles);
	}
}
