// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOPassiveNodeWidget.generated.h"

class UBorder;
class UTextBlock;

DECLARE_DELEGATE_OneParam(FOnPassiveNodeClicked, FName /*NodeId*/);

UENUM(BlueprintType)
enum class EMEOPassiveNodeVisualState: uint8
{
    Locked,
    CanAllocate,
    Root,
    AllocatedCommon,
    AllocatedWeaponSet1,
    AllocatedWeaponSet2
};

UCLASS()
class MEO_PROJECTV2_API UMEOPassiveNodeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    void InitializeNode(FName InNodeId, const FMEOPassiveNodeTableRow& InRow);
    void SetVisualState(EMEOPassiveNodeVisualState NewState);

    FName GetNodeId() const { return NodeId; }

    FOnPassiveNodeClicked OnNodeLeftClicked;
    FOnPassiveNodeClicked OnNodeRightClicked;

protected:
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> NodeBorder;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> NodeNameText;

private:
    FName NodeId = NAME_None;
    EMEOPassiveNodeType NodeType = EMEOPassiveNodeType::Normal;
};
