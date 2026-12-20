// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEOSkillSlotWidget.generated.h"

class UImage;
class UTextBlock;
class UProgressBar;
class UBorder;

UCLASS()
class MEO_PROJECTV2_API UMEOSkillSlotWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // 빈 슬롯 초기화 (키 라벨만 유지)
    UFUNCTION(BlueprintCallable, Category = "MEO|SkillBar")
    void SetEmptyState(const FText& InKeyBindLabel);

    // 장착된 스킬 정보 반영
    UFUNCTION(BlueprintCallable, Category = "MEO|SkillBar")
    void SetSkillState(
        const FText& InKeyBindLabel,
        FName InSkillRowName,
        int32 InSkillLevel,
        float InManaCost,
        bool bInAuraActive
    );

    // 쿨타임 표시 갱신 (Remaining <= 0 이면 숨김)
    UFUNCTION(BlueprintCallable, Category = "MEO|SkillBar")
    void SetCooldownState(float RemainingSeconds, float TotalSeconds);

    // 마나 부족 어둡게 처리
    UFUNCTION(BlueprintCallable, Category = "MEO|SkillBar")
    void SetInsufficientMana(bool bInsufficient);

    UFUNCTION(BlueprintPure, Category = "MEO|SkillBar")
    FName GetCurrentSkillRowName() const { return CurrentSkillRowName; }

    UFUNCTION(BlueprintPure, Category = "MEO|SkillBar")
    bool HasEquippedSkill() const { return !CurrentSkillRowName.IsNone(); }

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> SkillIconImage;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SkillNameText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SkillLevelText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> KeyBindText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ManaCostText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> AuraActiveBorder;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> CooldownOverlay;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> CooldownText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> InsufficientManaOverlay;

private:
    FName CurrentSkillRowName = NAME_None;
};
