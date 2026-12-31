// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOStashWidget.generated.h"

class UUniformGridPanel;
class UButton;
class AMEOPlayerState;
class UMEOInventoryComponent;
class UMEOInventorySlotWidget;

UCLASS()
class MEO_PROJECTV2_API UMEOStashWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "MEO|Stash")
    void BindToPlayerState(AMEOPlayerState* InPlayerState, UMEOInventoryComponent* InInventoryComp);

    UFUNCTION(BlueprintCallable, Category = "MEO|Stash")
    void RefreshStashGrid();

protected:
    virtual void NativeConstruct() override;

    //  WBP_Stash에서  할당할 슬롯 위젯 클래스 (WBP_InventorySlot 재사용 가능)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Stash")
    TSubclassOf<UMEOInventorySlotWidget> SlotWidgetClass;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUniformGridPanel> StashGridPanel;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> CloseButton;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Stash")
    int32 StashGridWidth = 12;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Stash")
    int32 StashGridHeight = 12;

private:
    void BuildGridSlotsIfNeeded();

    UFUNCTION()
    void HandleStashUpdated();

    UFUNCTION()
    void OnCloseButtonClicked();

    UPROPERTY()
    TWeakObjectPtr<AMEOPlayerState> BoundPlayerState;

    UPROPERTY()
    TWeakObjectPtr<UMEOInventoryComponent> BoundInventoryComp;

    UPROPERTY()
    TArray<TObjectPtr<UMEOInventorySlotWidget>> SlotWidgets;
};
