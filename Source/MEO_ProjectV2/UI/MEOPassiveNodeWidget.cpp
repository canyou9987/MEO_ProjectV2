// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOPassiveNodeWidget.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Input/Reply.h"

void UMEOPassiveNodeWidget::InitializeNode(FName InNodeId, const FMEOPassiveNodeTableRow& InRow)
{
    NodeId = InNodeId;
    NodeType = InRow.NodeType;

    if (NodeNameText)
    {
        NodeNameText->SetText(InRow.DisplayName);
    }

    //  툴팁으로 부여 스탯 요약 표시
    FString TooltipStr = InRow.DisplayName.ToString();
    for (const TPair<FName, float>& StatPair : InRow.StatModifiers)
    {
        TooltipStr += FString::Printf(TEXT("\n%s : %.2f"), *StatPair.Key.ToString(), StatPair.Value);
    }
    SetToolTipText(FText::FromString(TooltipStr));
}

void UMEOPassiveNodeWidget::SetVisualState(EMEOPassiveNodeVisualState NewState)
{
    if (!NodeBorder)
    {
        return;
    }

    FLinearColor Color = FLinearColor(0.18f, 0.18f, 0.18f, 1.0f);   //  Locked
    switch (NewState)
    {
    case EMEOPassiveNodeVisualState::CanAllocate:
        Color = FLinearColor(0.45f, 0.45f, 0.25f, 1.0f);
        break;
    case EMEOPassiveNodeVisualState::Root:
        Color = FLinearColor(0.85f, 0.70f, 0.20f, 1.0f);
        break;
    case EMEOPassiveNodeVisualState::AllocatedCommon:
        Color = FLinearColor(0.95f, 0.65f, 0.10f, 1.0f);
        break;
    case EMEOPassiveNodeVisualState::AllocatedWeaponSet1:
        Color = FLinearColor(0.20f, 0.65f, 0.95f, 1.0f);
        break;
    case EMEOPassiveNodeVisualState::AllocatedWeaponSet2:
        Color = FLinearColor(0.85f, 0.30f, 0.30f, 1.0f);
        break;
    default:
        break;
    }

    NodeBorder->SetBrushColor(Color);
}

FReply UMEOPassiveNodeWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        OnNodeLeftClicked.ExecuteIfBound(NodeId);
        return FReply::Handled();
    }

if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
{
    OnNodeRightClicked.ExecuteIfBound(NodeId);
    return FReply::Handled();
}

    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}
