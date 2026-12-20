// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEOCombatTypes.h"
#include "MEOSkillBarWidget.generated.h"

class UMEOSkillSlotWidget;
class UMEOSkillComponent;
class UMEOStatComponent;

UCLASS()
class MEO_PROJECTV2_API UMEOSkillBarWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    UFUNCTION(BlueprintCallable, Category = "MEO|SkillBar")
    void BindToCharacter(APawn* TargetCharacter);

    UFUNCTION(BlueprintCallable, Category = "MEO|SkillBar")
    void RefreshAllSlots();

protected:
    // 윗줄 (마우스 3칸: LMB / MMB / RMB)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_0;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_2;

    // 아랫줄 (키보드 6칸: Q / E / R / F / C / V)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_3;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_4;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_5;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_6;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_7;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOSkillSlotWidget> SkillSlot_8;

private:
    void CollectSlotWidgets();
    void RefreshSingleSlot(int32 SlotIndex);
    void RefreshManaStates();
    void RefreshCooldownStates();
    FText GetDefaultKeyLabel(int32 SlotIndex) const;

    UFUNCTION()
    void HandleSkillSlotUpdated(int32 SkillSlotIndex);

    UFUNCTION()
    void HandleSpiritAuraToggled(int32 SkillSlotIndex, bool bIsActive);

    UFUNCTION()
    void HandleSkillExecuted(
        int32 SkillSlotIndex,
        FName ActiveSkillRowName,
        const FMEODamagePacket& PreparedDamagePacket,
        AActor* TargetActor,
        FVector TargetLocation
    );

    UFUNCTION()
    void HandleManaChanged(float CurrentValue, float MaxValue);

    UPROPERTY()
    TArray<TObjectPtr<UMEOSkillSlotWidget>> SlotWidgets;

    TArray<float> CachedManaCosts;
    TArray<float> CachedBaseCooldowns;
    float CachedCurrentMana = 0.0f;

    TWeakObjectPtr<APawn> BoundCharacter;
    TWeakObjectPtr<UMEOSkillComponent> BoundSkillComp;
    TWeakObjectPtr<UMEOStatComponent> BoundStatComp;
};
