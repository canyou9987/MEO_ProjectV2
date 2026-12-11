// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOInventoryWidget.generated.h"

class UUniformGridPanel;
class UMEOInventoryComponent;
class UMEOInventorySlotWidget;

UCLASS()
class MEO_PROJECTV2_API UMEOInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    //  캐릭터 스폰/리스폰 시 인벤토리 컴포넌트 델리게이트 바인딩 및 즉시 렌더링
    UFUNCTION(BlueprintCallable, Category = "MEO/UI")
    void BindToInventoryComponent(UMEOInventoryComponent* InInventoryComp);

    //  현재 Inventory 배열을 순회해 12x5 그리드 칸 전체 갱신
    UFUNCTION(BlueprintCallable, Category = "MEO/UI")
    void RefreshInventoryGrid();

protected:
    //  개별 각자 칸에 생성할 슬룻 위젯 클래스 (WBP_InventorySlot 할당)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|UI")
    TSubclassOf<UMEOInventorySlotWidget> SlotWidgetClass;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUniformGridPanel> InventoryGridPanel;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UMEOInventorySlotWidget>MainHand1SlotWidget;
private:
    void BuildGridSlotsIfNeeded();

    UFUNCTION()
    void HandleInventoryUpdated();

    UFUNCTION()
    void HandleEquipmentUpdated(EMEOEquipmentSlot ChangedSlot);
    void RefreshEquipmentSlots();

    UPROPERTY()
    TWeakObjectPtr<UMEOInventoryComponent> BoundInventoryComp;

    UPROPERTY()
    TArray<TObjectPtr<UMEOInventorySlotWidget>> SlotWidgets;

    int32 CachedWidth = 0;
    int32 CachedHeight = 0;
};
