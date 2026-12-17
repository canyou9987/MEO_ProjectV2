// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOPassiveTreeWidget.h"
#include "MEO_ProjectV2/UI/MEOPassiveNodeWidget.h"
#include "MEO_ProjectV2/Component/MEOPassiveTreeComponent.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Rendering/DrawElements.h"

void UMEOPassiveTreeWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (ModeCommonButton)
    {
        ModeCommonButton->OnClicked.RemoveDynamic(this, &UMEOPassiveTreeWidget::OnClickModeCommon);
        ModeCommonButton->OnClicked.AddDynamic(this, &UMEOPassiveTreeWidget::OnClickModeCommon);
    }
    if (ModeSet1Button)
    {
        ModeSet1Button->OnClicked.RemoveDynamic(this, &UMEOPassiveTreeWidget::OnClickModeSet1);
        ModeSet1Button->OnClicked.AddDynamic(this, &UMEOPassiveTreeWidget::OnClickModeSet1);
    }
    if (ModeSet2Button)
    {
        ModeSet2Button->OnClicked.RemoveDynamic(this, &UMEOPassiveTreeWidget::OnClickModeSet2);
        ModeSet2Button->OnClicked.AddDynamic(this, &UMEOPassiveTreeWidget::OnClickModeSet2);
    }

    BuildNodeWidgets();
    RefreshPassiveTree();
}

int32 UMEOPassiveTreeWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    int32 OutLayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

    if (!PassiveTreeDataTable)
    {
        return OutLayerId;
    }

    const TArray<FName> RowNames = PassiveTreeDataTable->GetRowNames();
    TSet<FString> DrawnEdges;

    for (const FName& RowName : RowNames)
    {
        const FMEOPassiveNodeTableRow* RowA = PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(RowName, TEXT("NativePaint"));
        if (!RowA)
        {
            continue;
        }

        const FVector2D PosA = CanvasOriginOffset + RowA->GraphPosition;

        for (const FName& NeighborId : RowA->ConnectedNodeIds)
        {
            const FString EdgeKey = (RowName.ToString() < NeighborId.ToString())
                ? FString::Printf(TEXT("%s_%s"), *RowName.ToString(), *NeighborId.ToString())
                : FString::Printf(TEXT("%s_%s"), *NeighborId.ToString(), *RowName.ToString());

            if (DrawnEdges.Contains(EdgeKey))
            {
                continue;
            }
            DrawnEdges.Add(EdgeKey);

            const FMEOPassiveNodeTableRow* RowB = PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(NeighborId, TEXT("NativePaint"));
            if (!RowB)
            {
                continue;
            }

            const FVector2D PosB = CanvasOriginOffset + RowB->GraphPosition;
            TArray<FVector2D> Points = { PosA,PosB };

            FSlateDrawElement::MakeLines(
                OutDrawElements,
                OutLayerId,
                AllottedGeometry.ToPaintGeometry(),
                Points,
                ESlateDrawEffect::None,
                FLinearColor(0.55f, 0.55f, 0.55f, 0.85f),
                true,
                2.5f
            );
        }
    }

    return OutLayerId + 1;
}

void UMEOPassiveTreeWidget::BindToPassiveTreeComponent(UMEOPassiveTreeComponent* InPassiveComp)
{
    if (BoundPassiveComp.IsValid())
    {
        BoundPassiveComp->OnPassiveNodeAllocated.RemoveDynamic(this, &UMEOPassiveTreeWidget::HandlePassiveChanged);
        BoundPassiveComp->OnPassiveNodeRefunded.RemoveDynamic(this, &UMEOPassiveTreeWidget::HandlePassiveChanged);
        BoundPassiveComp->OnPassivePointsChanged.RemoveDynamic(this, &UMEOPassiveTreeWidget::HandlePointsChanged);
    }

    BoundPassiveComp = InPassiveComp;

    if (BoundPassiveComp.IsValid())
    {
        BoundPassiveComp->OnPassiveNodeAllocated.AddDynamic(this, &UMEOPassiveTreeWidget::HandlePassiveChanged);
        BoundPassiveComp->OnPassiveNodeRefunded.AddDynamic(this, &UMEOPassiveTreeWidget::HandlePassiveChanged);
        BoundPassiveComp->OnPassivePointsChanged.AddDynamic(this, &UMEOPassiveTreeWidget::HandlePointsChanged);
    }

    RefreshPassiveTree();
}

void UMEOPassiveTreeWidget::RefreshPassiveTree()
{
    if (!BoundPassiveComp.IsValid())
    {
        return;
    }

    if (PointsStatusText)
    {
        PointsStatusText->SetText(FText::FromString(FString::Printf(
            TEXT("공용: %d | 세트1: %d | 세트2: %d (현재 모드: %s)"),
            BoundPassiveComp->GetUnspentCommonPoints(),
            BoundPassiveComp->GetUnspentWeaponSet1Points(),
            BoundPassiveComp->GetUnspentWeaponSet2Points(),
            CurrentAllocateMode == 0 ? TEXT("공용") : (CurrentAllocateMode == 1 ? TEXT("세트1") : TEXT("세트2")
                ))));
    }
    const TArray<FName>& CommonNodes = BoundPassiveComp->GetCommonPassiveNodes();
    const TArray<FName>& Set1Nodes = BoundPassiveComp->GetWeaponSet1PassiveNodes();
    const TArray<FName>& Set2Nodes = BoundPassiveComp->GetWeaponSet2PassiveNodes();

    for (const TPair<FName, TObjectPtr<UMEOPassiveNodeWidget>>& Pair : NodeWidgetMap)
    {
        const FName NodeId = Pair.Key;
        UMEOPassiveNodeWidget* NodeWidget = Pair.Value;
        if (!NodeWidget)
        {
            continue;
        }

        const FMEOPassiveNodeTableRow* Row = PassiveTreeDataTable
            ? PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(NodeId, TEXT("RefreshPassiveTree"))
            : nullptr;

        if (Row && Row->NodeType == EMEOPassiveNodeType::ClassStart)
        {
            NodeWidget->SetVisualState(EMEOPassiveNodeVisualState::Root);
        }
        else if (CommonNodes.Contains(NodeId))
        {
            NodeWidget->SetVisualState(EMEOPassiveNodeVisualState::AllocatedCommon);
        }
        else if (Set1Nodes.Contains(NodeId))
        {
            NodeWidget->SetVisualState(EMEOPassiveNodeVisualState::AllocatedWeaponSet1);
        }
        else if (Set2Nodes.Contains(NodeId))
        {
            NodeWidget->SetVisualState(EMEOPassiveNodeVisualState::AllocatedWeaponSet2);
        }
        else if (BoundPassiveComp->CanAllocateNode(NodeId,CurrentAllocateMode))
        {
            NodeWidget->SetVisualState(EMEOPassiveNodeVisualState::CanAllocate);
        }
        else
        {
            NodeWidget->SetVisualState(EMEOPassiveNodeVisualState::Locked);
        }
    }
}

void UMEOPassiveTreeWidget::SetAllocateMode(int32 NewWeaponSetIndex)
{
    CurrentAllocateMode = FMath::Clamp(NewWeaponSetIndex, 0, 2);
    RefreshPassiveTree();
}

void UMEOPassiveTreeWidget::BuildNodeWidgets()
{
    if (!NodeCanvas || !PassiveTreeDataTable || !NodeWidgetClass)
    {
        return;
    }

    NodeCanvas->ClearChildren();
    NodeWidgetMap.Empty();

    const TArray<FName> RowNames = PassiveTreeDataTable->GetRowNames();
    for (const FName& RowName : RowNames)
    {
        const FMEOPassiveNodeTableRow* Row = PassiveTreeDataTable->FindRow<FMEOPassiveNodeTableRow>(
            RowName, TEXT("BuildNodeWidgets"));
        if (!Row)
        {
            continue;
        }

        UMEOPassiveNodeWidget* NodeWidget = CreateWidget<UMEOPassiveNodeWidget>(GetOwningPlayer(), NodeWidgetClass);
        if (!NodeWidget)
        {
            continue;
        }

        NodeWidget->InitializeNode(RowName, *Row);
        NodeWidget->OnNodeLeftClicked.BindUObject(this, &UMEOPassiveTreeWidget::HandleNodeLeftClicked);
        NodeWidget->OnNodeRightClicked.BindUObject(this, &UMEOPassiveTreeWidget::HandleNodeRightClicked);

        if (UCanvasPanelSlot* CanvasSlot = NodeCanvas->AddChildToCanvas(NodeWidget))
        {
            CanvasSlot->SetSize(NodeWidgetSize);
            CanvasSlot->SetPosition(CanvasOriginOffset + Row->GraphPosition - (NodeWidgetSize * 0.5f));
        }
        NodeWidgetMap.Add(RowName, NodeWidget);
    }
}

void UMEOPassiveTreeWidget::HandleNodeLeftClicked(FName NodeId)
{
    if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
    {
        PC->RequestAllocatePassiveNode(NodeId, CurrentAllocateMode);
    }
}

void UMEOPassiveTreeWidget::HandleNodeRightClicked(FName NodeId)
{
    if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
    {
        //  공용/세트1/세트2 중 실제 투자된 브랜치로 환불 요청
        int32 TargetSet = CurrentAllocateMode;
        if (BoundPassiveComp.IsValid())
        {
            if (BoundPassiveComp->GetCommonPassiveNodes().Contains(NodeId))
            {
                TargetSet = 0;
            }
            else if (BoundPassiveComp->GetWeaponSet1PassiveNodes().Contains(NodeId))
            {
                TargetSet = 1;
            }
            else if (BoundPassiveComp->GetWeaponSet2PassiveNodes().Contains(NodeId))
            {
                TargetSet = 2;
            }
        }
        PC->RequestRefundPassiveNode(NodeId, TargetSet);
    }
}

void UMEOPassiveTreeWidget::HandlePassiveChanged(FName NodeId, int32 WeaponSetIndex)
{
    RefreshPassiveTree();
}

void UMEOPassiveTreeWidget::HandlePointsChanged(int32 CommonPts, int32 Set1Pts, int32 Set2Pts)
{
    RefreshPassiveTree();
}
//  이둘은 인자값 까지 받는 주제 왜 호출하는건
//  RefreshPassiveTree();
//  뿐이지?

/*
    OnPassiveNodeAllocated / OnPassiveNodeRefunded / OnPassivePointsChanged 델리게이트가 원래 해당 인자들로 선언되어 있어서,
    AddDynamic으로 바인딩할 UFUNCTION()의 시그니처(매개변수 개수·타입)를 반드시 맞춰야 하기 때문입니다.
    노드 하나가 찍히거나 환불되면 해당 노드뿐 아니라 인접 노드들의 CanAllocate 색상과 상단 포인트 문구도 같이 바뀌어야 하므로,
    현재는 인자를 따로 쓰지 않고 RefreshPassiveTree()로 한 번에 전체를 갱신하는 구조입니다.
*/
