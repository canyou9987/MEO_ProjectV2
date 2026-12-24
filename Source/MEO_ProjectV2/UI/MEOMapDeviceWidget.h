// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOMapDeviceWidget.generated.h"

class AMEOMapDeviceActor;
class AMEOPlayerCharacter;
class UMEOInventoryComponent;
class UButton;
class UScrollBox;
class UTextBlock;

UCLASS()
class MEO_PROJECTV2_API UMEOWaystoneSelectButton : public UObject
{
    GENERATED_BODY()

public:
    FGuid WaystoneInstanceId;

    UPROPERTY()
    TObjectPtr<class UMEOMapDeviceWidget> OwnerWidget = nullptr;

    UFUNCTION()
    void HandleClicked();
};



UCLASS()
class MEO_PROJECTV2_API UMEOMapDeviceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "MEO|MapDevice")
    void InitializeMapDeviceUI(AMEOMapDeviceActor* InMapDevice, AMEOPlayerCharacter* InPlayerCharacter);

    void SelectWaystone(const FGuid& WaystoneInstanceId);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UFUNCTION()
    void HandleInventoryUpdated();  //  이거 인터페이스로 가능하지 않을까? 여러번 등장하는거 같은데?
    //  OnInventoryUpdated 델리게이트 구독 자체가 이미 인벤토리와 UI를 분리하는 표준 패턴이라 굳이 인터페이스로 묶지 않아도 깔끔함

    UFUNCTION()
    void HandleActivateClicked();

    UFUNCTION()
    void HandleCloseClicked();

    void RefreshWaystoneList();
    void RefreshSelectedDetails();

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UScrollBox> WaystoneListBox = nullptr;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SelectedTitleText = nullptr;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SelectedInfoText = nullptr;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> ActiveButton = nullptr;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> CloseButton = nullptr;

private:
    TWeakObjectPtr<AMEOMapDeviceActor> TargetMapDevice;
    TWeakObjectPtr<AMEOPlayerCharacter> BoundPlayerCharacter;
    TWeakObjectPtr<UMEOInventoryComponent> BoundInventoryComp;

    FGuid SelectedWaystoneId;

    UPROPERTY()
    TArray<TObjectPtr<UMEOWaystoneSelectButton>>ButtonHandlers;

};
