// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOMapDeviceWidget.h"
#include "MEO_ProjectV2/World/MEOMapDeviceActor.h"
#include "MEO_ProjectV2/Character/MEOPlayerCharacter.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"

void UMEOWaystoneSelectButton::HandleClicked()
{
    if (IsValid(OwnerWidget))
    {
        OwnerWidget->SelectWaystone(WaystoneInstanceId);
    }
}
void UMEOMapDeviceWidget::InitializeMapDeviceUI(AMEOMapDeviceActor* InMapDevice, AMEOPlayerCharacter* InPlayerCharacter)
{
    if (BoundInventoryComp.IsValid())
    {
        BoundInventoryComp->OnInventoryUpdated.RemoveDynamic(this, &UMEOMapDeviceWidget::HandleInventoryUpdated);
    }

    TargetMapDevice = InMapDevice;
    BoundPlayerCharacter = InPlayerCharacter;
    BoundInventoryComp = InPlayerCharacter ? InPlayerCharacter->FindComponentByClass<UMEOInventoryComponent>() : nullptr;

    if (BoundInventoryComp.IsValid())
    {
        BoundInventoryComp->OnInventoryUpdated.AddDynamic(this, &UMEOMapDeviceWidget::HandleInventoryUpdated);
    }

    SelectedWaystoneId.Invalidate();    //  Invalidate()는 검사하는 함수 아닌가? 어디 받는곳 없이 그냥 검만해?이거 NULL일경우 뭐 하는거 없이?
    /*
    * 검사 함수가 아니라 GUID를 빈 값(무효 상태)으로 초기화(리셋)하는 함수입니다.
    */
    RefreshWaystoneList();
    RefreshSelectedDetails();
}

void UMEOMapDeviceWidget::SelectWaystone(const FGuid& WaystoneInstanceId)
{
    SelectedWaystoneId = WaystoneInstanceId;
    RefreshSelectedDetails();
}

void UMEOMapDeviceWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (ActiveButton)
    {   
        ActiveButton->OnClicked.RemoveDynamic(this, &UMEOMapDeviceWidget::HandleActivateClicked);
        ActiveButton->OnClicked.AddDynamic(this, &UMEOMapDeviceWidget::HandleActivateClicked);
        //  쓰읍 매번 할때마다 느끼는건데 이거 메크로로 못하나?그냥
        //  ActiveButton->OnClicked.InitDynmic(this, &UMEOMapDeviceWidget::HandleActivateClicked); 이런 형식으로?
        //  그러면 그냥 받은거 가지고 Remove,Add 자동으로 하게? 매번칠때마다 불편하네??
        //  <- 무려 있다.
        //  ActiveButton->OnClicked.AddUniqueDynamic(this, &UMEOMapDeviceWidget::HandleActivateClicked);
        //  무려 Remove + Add를 한번에 하는 녀석이긴하다!
        //  근데 그냥 안전하게 Remove,Add 쓰자....그래도 명시적으로 저렇게 적어야지 가독성이 좋지....
    }

    if (CloseButton)
    {
        CloseButton->OnClicked.RemoveDynamic(this, &UMEOMapDeviceWidget::HandleCloseClicked);
        CloseButton->OnClicked.AddDynamic(this, &UMEOMapDeviceWidget::HandleCloseClicked);
    }

    RefreshWaystoneList();
    RefreshSelectedDetails();
}

void UMEOMapDeviceWidget::NativeDestruct()
{
    if (BoundInventoryComp.IsValid())
    {
        BoundInventoryComp->OnInventoryUpdated.RemoveDynamic(this, &UMEOMapDeviceWidget::HandleInventoryUpdated);
    }
    Super::NativeDestruct();
}

void UMEOMapDeviceWidget::HandleInventoryUpdated()
{
    RefreshWaystoneList();
    RefreshSelectedDetails();
}

void UMEOMapDeviceWidget::HandleActivateClicked()
{
    if (!SelectedWaystoneId.IsValid() || !TargetMapDevice.IsValid())
    {
        return;
    }

    if (AMEOPlayerController* PC = Cast<AMEOPlayerController>(GetOwningPlayer()))
    {
        PC->RequestActivateMapDevice(TargetMapDevice.Get(), SelectedWaystoneId);
        RemoveFromParent();
    }
}

void UMEOMapDeviceWidget::HandleCloseClicked()
{
    RemoveFromParent();
}

void UMEOMapDeviceWidget::RefreshWaystoneList()
{
    if (!WaystoneListBox || !WidgetTree)
    {
        return;
    }

    WaystoneListBox->ClearChildren();
    ButtonHandlers.Empty();

    UMEOInventoryComponent* InvComp = BoundInventoryComp.Get();
    UDataTable* ItemDT = InvComp ? InvComp->GetItemBaseDataTable() : nullptr;
    if (!InvComp || !ItemDT)
    {
        return;
    }

    //  인벤토리에서 해당 아이템 찾아서 정보를 얻어는건가?
    for (const FMEOInventoryItemInstance& Item : InvComp->GetInventoryItems())
    {
        if (!Item.IsValid())
        {
            continue;
        }

        const FMEOItemBaseRow* BaseRow = ItemDT->FindRow<FMEOItemBaseRow>(Item.ItemBaseRowName, TEXT("MapDeviceList"));
        if (!BaseRow || !BaseRow->IsWayStoneBase())
        {
            continue;
        }

        UButton* ItemButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
        Label->SetText(FText::Format(
            FText::FromString(TEXT("[T{0}] {1}")),
            FText::AsNumber(BaseRow->WaystoneTier),
            BaseRow->DisplayName
        ));
        ItemButton->SetContent(Label);

        UMEOWaystoneSelectButton* Handler = NewObject<UMEOWaystoneSelectButton>(this);
        Handler->OwnerWidget = this;
        Handler->WaystoneInstanceId = Item.InstanceId;
        ItemButton->OnClicked.AddDynamic(Handler, &UMEOWaystoneSelectButton::HandleClicked);

        ButtonHandlers.Add(Handler);
        WaystoneListBox->AddChild(ItemButton);
    }
}

void UMEOMapDeviceWidget::RefreshSelectedDetails()
{
    const bool bHasSelection = SelectedWaystoneId.IsValid();
    if (ActiveButton)
    {
        ActiveButton->SetIsEnabled(bHasSelection);
    }

    //  초기 상태 : 인벤토리와 DT는 가지고 있지만,아직 선택한 경로석은 선택하지 않는 상태
    if (!bHasSelection || !BoundInventoryComp.IsValid() || !BoundInventoryComp->GetItemBaseDataTable())
    {
        if (SelectedTitleText) SelectedTitleText->SetText(FText::FromString(TEXT("경로석을 선택하세요")));
        if (SelectedInfoText) SelectedInfoText->SetText(FText::GetEmpty());

        return;
    }

    const FMEOInventoryItemInstance* FoundItem = BoundInventoryComp->GetInventoryItems().FindByPredicate(
        [this](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.IsValid() && Entry.InstanceId == SelectedWaystoneId;
        }
    );
    if (!FoundItem)
    {
        SelectedWaystoneId.Invalidate();
        if (ActiveButton) ActiveButton->SetIsEnabled(false);
        return;
    }

    const FMEOItemBaseRow* BaseRow = BoundInventoryComp->GetItemBaseDataTable()->FindRow<FMEOItemBaseRow>(
        FoundItem->ItemBaseRowName, TEXT("MapDeviceDetails")
    );
    if (!BaseRow)
    {
        return;
    }

    //const int32 AreaLevel = 64 + FMath::Clamp(BaseRow->WaystoneTier, 1, 16);
    const int32 AreaLevel = FMath::Clamp(BaseRow->WaystoneTier, 1, 16) * 2; // 티어*2
    //  이거 시작 레벨을 1레벨 부터 시작 해야할거 같은데?
    //  PoE2는 액터 스토리밀면서 레벨업을하는데 우리는....?
    //  그래서 1레벨 부터 시작하는게 맞다
    //  흠 근데 배수를 2~3레벨을 걸면 얼추 맞을거 같은데? 그러면 2~32 레벨이 될테니깐?
    const int32 PortalCount = FMath::Max(1, 6 - FMath::Max(0, FoundItem->Modifiers.Num() - 2));

    FString DetailStr = FString::Printf(
        TEXT("티어: %d | 지역 레벨: %d\n예상 포탈: %d개\n목적지: %s\n"),
        BaseRow->WaystoneTier,
        AreaLevel,
        PortalCount,
        *BaseRow->TargetMapLevelName.ToString()
    );

    if (FoundItem->Modifiers.Num() > 0)
    {
        DetailStr += TEXT("\n[모디파이어]\n");
        for (const FMEOItemModifierInstance& Mod : FoundItem->Modifiers)
        {
            DetailStr += FString::Printf(TEXT("- %s : %.2f\n"), *Mod.StatTag.ToString(), Mod.RolledValue);
        }
    }

    if (SelectedTitleText) SelectedTitleText->SetText(BaseRow->DisplayName);
    if (SelectedInfoText) SelectedInfoText->SetText(FText::FromString(DetailStr));
}
