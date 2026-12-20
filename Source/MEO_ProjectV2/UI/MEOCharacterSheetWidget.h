// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEOCharacterSheetWidget.generated.h"

class UTextBlock;
class UMEOStatComponent;


UCLASS()
class MEO_PROJECTV2_API UMEOCharacterSheetWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    virtual void NativeDestruct() override;

    UFUNCTION(BlueprintCallable, Category = "MEO|CharacterSheet")
    void BindToStatComponent(UMEOStatComponent* InStatComp);

    UFUNCTION(BlueprintCallable, Category = "MEO|CharacterSheet")
    void RefreshCharacterSheet();

protected:
    //  --- 상단 능력치 (Attribute) ---
    UPROPERTY(meta = (BindWidgetOptional))
    //  힘
    TObjectPtr<UTextBlock> StrengthText;

    //  민첩
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DexterityText;

    //  지능
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> IntelligenceText;

    //  --- 자원 요약 (Resource 4칸) ---
    
    //  체력
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> LifeSummaryText;

    //  ES
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> EnergyShieldSummaryText;

    //  마나
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ManaSummaryText;

    //  정신력
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SpiritSummaryText;

    //  --- 방어 요약 (Defenses 3칸) ---
    
    //  방어도
    UPROPERTY(meta = (BindWidgetOptional))  
    TObjectPtr<UTextBlock> ArmorText;

    //  회피
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> EvasionText;

    //  이건뭐지?
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> BlockText;

    // --- 저항 (Resistances 2x2) ---
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> FireResText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ColdResText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> LightningResText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ChaosResText;

    //  --- 하단 상세 수치 (Details) ---
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DetailMaxLifeText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DetailMaxESText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DetailMaxManaText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DetailAccuracyText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DetailCritChanceText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DetailCritMultiText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DetailAttackSpeedText;

private:
    UFUNCTION()
    void HandleStatsRecalculated();

    TWeakObjectPtr<UMEOStatComponent> BoundStatComp;
};
