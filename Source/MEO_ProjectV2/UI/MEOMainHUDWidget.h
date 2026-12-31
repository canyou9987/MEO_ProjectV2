// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOMainHUDWidget.generated.h"

class UProgressBar;
class UTextBlock;
class UMEOStatComponent;
class UMEOInventoryWidget;
class UMEOPassiveTreeWidget;
class UMEOSkillMenuWidget;
class UMEOSkillBarWidget;
class UMEOCharacterSheetWidget;
class UMEOMonsterInfoWidget;
class UMEOStashWidget;

UCLASS()
class MEO_PROJECTV2_API UMEOMainHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    virtual void NativeConstruct() override;

    //  캐릭터 스폰/리스폰 시 StatComponent 및 InventoryComponent 델리게이트 일괄 바인딩
    UFUNCTION(BlueprintCallable, Category = "MEO|HUD")
    void BindToCharacter(APawn* TargetCharacter);

    //  단축키(I키 등) 입력 시 해당 패널 위젯 가시성 제어
    UFUNCTION(BlueprintCallable, Category = "MEO|HUD")
    void SetWindowVisibility(EMEOUIWindowType WindowType, bool bVisible);

    UFUNCTION(BlueprintCallable, Category = "MEO|HUD")
    void SetTargetMonsterInfo(AActor* TargetMonster);

    bool IsUIWindowVisible(EMEOUIWindowType WindowType) const;

protected:
    //  좌측 생명력 게이지 & 수치
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> HealthProgressBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> HealthValueText;

    //  우측 마나 게이지 & 수치
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> ManaProgressBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ManaValueText;

    //  에너지 보호막 (ES) 게이지 (선택)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> EnergyShieldProgressBar;

    //  토글형 인벤토리 위젯 (WBP_MainHUD 내부에 배치한 WBP_Inventory)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventoryWidget> InventoryWindowWidget;

    //  패시브 트리 위젯
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOPassiveTreeWidget> PassiveTreeWindowWidget;

    //  스킬 슬룻 위젯
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillMenuWidget> SkillMenuWindowWidget;

    //  스킬 바 위젯
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillBarWidget> SkillBarWidget;

    //  캐릭터 스텟 시트
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOCharacterSheetWidget> CharacterSheetWindowWidget;

    //  타겟 몬스터 인포
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOMonsterInfoWidget> MonsterInfoWidget;

    //  스테쉬 인벤토리 
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOStashWidget> StashWindowWidget;

private:
    UFUNCTION()
    void HandleHealthChanged(float CurrentValue, float MaxValue);

    UFUNCTION()
    void HandleManaChanged(float CurrentValue, float MaxValue);

    UFUNCTION()
    void HandleEnergyShieldChanged(float CurrentValue, float MaxValue);

    UPROPERTY()
    TWeakObjectPtr<UMEOStatComponent> BoundStatComp;
};
