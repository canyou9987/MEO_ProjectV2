// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEOMonsterInfoWidget.generated.h"

class UProgressBar;
class UTextBlock;
class UHorizontalBox;
class UMEOStatComponent;
class AMEOMonsterBase;

UCLASS()
class MEO_PROJECTV2_API UMEOMonsterInfoWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    //  nullptr 전달 시 위젯 숨김 및 델리게이트 해제
    UFUNCTION(BlueprintCallable, Category = "MEO|HUD|Monster")
    void SetTargetMonster(AActor* TargetMonster);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> MonsterNameText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> MonsterRarityText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> MonsterHealthBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> MonsterHealthText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> MonsterESBar;

    //  흠 캐릭터 작성할때 기절 한계치를 작성 안했었나? 꽉차면 몇초동안 기절하는 CC가 되고 기절후에는 CC 스텍이 쌓이는데 저항되는?

    //  추후 Affix / 디버프 아이콘 + 호버 툴팁 추가용 컨테이너
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UHorizontalBox> AffixIconBox;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UHorizontalBox> DebuffIconBox;

private:
    void UnbindCurrentMonster();

    UFUNCTION()
    void HandleHealthChanged(float CurrentValue, float MaxValue);

    UFUNCTION()
    void HandleEnergyShieldChanged(float CurrentValue, float MaxValue);

    UPROPERTY()
    TWeakObjectPtr<AMEOMonsterBase> BoundMonster;

    UPROPERTY()
    TWeakObjectPtr<UMEOStatComponent> BoundStatComp;
};
