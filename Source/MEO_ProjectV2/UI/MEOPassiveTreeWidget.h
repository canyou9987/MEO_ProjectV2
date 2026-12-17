// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOPassiveTreeWidget.generated.h"

class UCanvasPanel;
class UTextBlock;
class UButton;
class UDataTable;
class UMEOPassiveTreeComponent;
class UMEOPassiveNodeWidget;

UCLASS()
class MEO_PROJECTV2_API UMEOPassiveTreeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    virtual void NativeConstruct() override;
    virtual int32 NativePaint(
        const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled
    )const override;

    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void BindToPassiveTreeComponent(UMEOPassiveTreeComponent* InPassiveComp);

    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void RefreshPassiveTree();

    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void SetAllocateMode(int32 NewWeaponSetIndex);

protected:

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|PassiveTree")
    TObjectPtr<UDataTable> PassiveTreeDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|PassiveTree")
    TSubclassOf<UMEOPassiveNodeWidget> NodeWidgetClass;

    //  GraphPosition(0,0)이 배치될 캔버스 내 기준 좌표
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|PassiveTree")
    FVector2D CanvasOriginOffset = FVector2D(450.0f, 520.0f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|PassiveTree")
    FVector2D NodeWidgetSize = FVector2D(110.0f, 54.0f);

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UCanvasPanel> NodeCanvas;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> PointsStatusText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> ModeCommonButton;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> ModeSet1Button;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> ModeSet2Button;

private:
    void BuildNodeWidgets();
    void HandleNodeLeftClicked(FName NodeId);
    void HandleNodeRightClicked(FName NodeId);

    UFUNCTION()
    void HandlePassiveChanged(FName NodeId, int32 WeaponSetIndex);

    UFUNCTION()
    void HandlePointsChanged(int32 CommonPts, int32 Set1Pts, int32 Set2Pts);

    UFUNCTION()
    void OnClickModeCommon() { SetAllocateMode(0); }

    UFUNCTION()
    void OnClickModeSet1() { SetAllocateMode(1); }
    UFUNCTION()
    void OnClickModeSet2() { SetAllocateMode(2); }

    UPROPERTY()
    TWeakObjectPtr<UMEOPassiveTreeComponent> BoundPassiveComp;

    UPROPERTY()
    TMap<FName, TObjectPtr<UMEOPassiveNodeWidget>> NodeWidgetMap;

    //  0 = 공용, 1 = 무기세트 1, 2 = 무기세트2
    int32 CurrentAllocateMode = 0;
};
