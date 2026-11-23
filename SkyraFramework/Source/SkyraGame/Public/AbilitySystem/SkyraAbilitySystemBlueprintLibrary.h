// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "GameplayEffectTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "SkyraAbilitySystemBlueprintLibrary.generated.h"

class AActor;
class UAbilitySystemComponent;

/**
 * Blueprint helpers for common Skyra ability-system operations.
 */
UCLASS()
class SKYRAGAME_API USkyraAbilitySystemBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem")
	static bool ApplySetByCallerDamageEffectToActor(AActor* TargetActor, float DamageAmount);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem")
	static FGameplayEffectSpecHandle MakeSetByCallerDamageEffectSpec(UAbilitySystemComponent* SourceASC, float DamageAmount, float Level = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem")
	static FGameplayEffectSpecHandle MakeSetByCallerHealEffectSpec(UAbilitySystemComponent* SourceASC, float HealAmount, float Level = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem")
	static bool ApplyGameplayEffectSpecToSelf(UAbilitySystemComponent* ASC, const FGameplayEffectSpecHandle& SpecHandle);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem")
	static bool ApplyGameplayEffectSpecToTargetASC(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, const FGameplayEffectSpecHandle& SpecHandle);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem")
	static bool ApplyGameplayEffectSpecToTargetActor(UAbilitySystemComponent* SourceASC, AActor* TargetActor, const FGameplayEffectSpecHandle& SpecHandle);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem", meta = (AdvancedDisplay = "OptionalSpecHandle", AutoCreateRefTerm = "OptionalSpecHandle"))
	static bool ApplySetByCallerDamageEffectToSelf(UAbilitySystemComponent* ASC, float DamageAmount, const FGameplayEffectSpecHandle& OptionalSpecHandle);

	static bool ApplySetByCallerDamageEffectToSelf(UAbilitySystemComponent* ASC, float DamageAmount);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem", meta = (AdvancedDisplay = "OptionalSpecHandle", AutoCreateRefTerm = "OptionalSpecHandle"))
	static bool ApplySetByCallerHealEffectToSelf(UAbilitySystemComponent* ASC, float HealAmount, const FGameplayEffectSpecHandle& OptionalSpecHandle);

	static bool ApplySetByCallerHealEffectToSelf(UAbilitySystemComponent* ASC, float HealAmount);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem", meta = (AdvancedDisplay = "OptionalSpecHandle", AutoCreateRefTerm = "OptionalSpecHandle"))
	static bool ApplySetByCallerDamageEffectToTargetASC(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, float DamageAmount, const FGameplayEffectSpecHandle& OptionalSpecHandle);

	static bool ApplySetByCallerDamageEffectToTargetASC(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, float DamageAmount);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem", meta = (AdvancedDisplay = "OptionalSpecHandle", AutoCreateRefTerm = "OptionalSpecHandle"))
	static bool ApplySetByCallerDamageEffectToTargetActor(UAbilitySystemComponent* SourceASC, AActor* TargetActor, float DamageAmount, const FGameplayEffectSpecHandle& OptionalSpecHandle);

	static bool ApplySetByCallerDamageEffectToTargetActor(UAbilitySystemComponent* SourceASC, AActor* TargetActor, float DamageAmount);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem", meta = (AdvancedDisplay = "OptionalSpecHandle", AutoCreateRefTerm = "OptionalSpecHandle"))
	static bool ApplySetByCallerHealEffectToTargetASC(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, float HealAmount, const FGameplayEffectSpecHandle& OptionalSpecHandle);

	static bool ApplySetByCallerHealEffectToTargetASC(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, float HealAmount);

	UFUNCTION(BlueprintCallable, Category = "Skyra|AbilitySystem", meta = (AdvancedDisplay = "OptionalSpecHandle", AutoCreateRefTerm = "OptionalSpecHandle"))
	static bool ApplySetByCallerHealEffectToTargetActor(UAbilitySystemComponent* SourceASC, AActor* TargetActor, float HealAmount, const FGameplayEffectSpecHandle& OptionalSpecHandle);

	static bool ApplySetByCallerHealEffectToTargetActor(UAbilitySystemComponent* SourceASC, AActor* TargetActor, float HealAmount);
};
