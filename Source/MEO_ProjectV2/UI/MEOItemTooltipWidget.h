// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOItemTooltipWidget.generated.h"

class UBorder;
class UTextBlock;
class UDataTable;

UCLASS()
class MEO_PROJECTV2_API UMEOItemTooltipWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    //  아이템 인스턴스와 마스터 데이터 테이블을 받아 툴팁 UI 전체 갱신
    UFUNCTION(BlueprintCallable, Category = "MEO|Tooltip")
    void SetupTooltip(const FMEOInventoryItemInstance& ItemInstance, const UDataTable* ItemBaseDataTable);

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    //  희귀도별 헤더 배경색 반환
    static FLinearColor GetRarityHeaderColor(EMEOItemRarity Rarity);

    //  접사 1줄을 읽기 쉬운 한국어 설명 문자열로 포맷팅
    static FString FormatModifierLine(const FMEOItemModifierInstance& Mod, bool bShowTier, bool bShowDetailedRanges = false);

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> HeaderBorder;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ItemNameText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> BaseStatsText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> RequirementsText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ImplicitModsText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ExplicitModsText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> CorruptedText;

private:
    void RefreshModifierTexts(bool bShowDetailedRanges);

    FMEOInventoryItemInstance CachedItemInstance;
    TWeakObjectPtr<const UDataTable> CachedItemBaseDataTable;
    bool bLastAltDown = false;
};
