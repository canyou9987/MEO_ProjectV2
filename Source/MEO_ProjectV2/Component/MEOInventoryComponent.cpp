// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/SubSystem/MEOEconomySubsystem.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerController.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "MEO_ProjectV2/Component/MEOPassiveTreeComponent.h"
// Sets default values for this component's properties
UMEOInventoryComponent::UMEOInventoryComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
	// ...
}


// Called when the game starts
void UMEOInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}

void UMEOInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UMEOInventoryComponent, InventoryItems);
    DOREPLIFETIME(UMEOInventoryComponent, ReplicatedEquippedItems);
    DOREPLIFETIME(UMEOInventoryComponent, ActiveWeaponSet);
}

void UMEOInventoryComponent::SetItemBaseDataTable(UDataTable* InItemBaseDataTable)
{
    ItemBaseDataTable = InItemBaseDataTable;
}

bool UMEOInventoryComponent::CanPlaceItemAt(FIntPoint TopLeft, FIntPoint ItemSize, FGuid IgnoreInstanceId) const
{
    if (ItemSize.X <= 0 || ItemSize.Y <= 0)
    {
        return false;
    }

    //  1. 격자 경계(0~GridWidth-1,0~GridHeight-1) 초과 여부 검사
    if (TopLeft.X<0 || TopLeft.Y<0 ||
        (TopLeft.X + ItemSize.X)>GridWidth ||
        (TopLeft.Y + ItemSize.Y)>GridHeight)
    {
        return false;
    }

    //  기존 배치된 아이템들과 2D 사각형 영역(AABB) 겹침 검사
    const int32 NewRight = TopLeft.X + ItemSize.X;
    const int32 NewBottom = TopLeft.Y + ItemSize.Y;

    for (const FMEOInventoryItemInstance& Existing : InventoryItems)
    {
        if (!Existing.IsValid() || Existing.InstanceId == IgnoreInstanceId)
        {
            continue;
        }

        const FIntPoint ExistingSize = GetItemGridSize(Existing.ItemBaseRowName);
        const int32 ExLeft = Existing.GridPosition.X;
        const int32 ExTop = Existing.GridPosition.Y;
        const int32 ExRight = ExLeft + ExistingSize.X;
        const int32 ExBottom = ExTop + ExistingSize.Y;

        const bool bOverlapsX = (TopLeft.X < ExRight) && (NewRight > ExLeft);       //  아이템의 X 길이가 기존의 배치된 아이템의 X값을 체크하는건가?
        const bool bOverlapsY = (TopLeft.Y < ExBottom) && (NewBottom > ExTop);      //  아이템의 Y 길이가 기존의 배치된 아이템의 Y값을 체크하는건가?

        if (bOverlapsX && bOverlapsY)
        {
            return false;
        }
    }
    //  신기하네,코드상으로 기존 배치된 아이템의 사각형 영역과 내가 놓을 아이템의 삭가형을 비교가 가능하다는게?
    //  그러면 이게 코드상으로 존재하는건데,이것 쓰는곳은 어디지?역시 인벤토리 창인가?아니면 플레이어인가?
    //  아니면 아이템 자신인가? 본인이 그 자리에 들어가야하니깐,
    //  인벤토리를 열고 아이템을 클릭하면 그 사각형이 되서 마우스커서가 될태니깐,조작계에서 조건식을 돌리는건가?
    //  실패하면 바닥에 떨구게?
    return true;

}

bool UMEOInventoryComponent::FindFirstAvailableSlot(FIntPoint ItemSize, FIntPoint& OutGridPos) const
{
    // POE2 방식: 좌측 열(Column)부터 상단->하단 순으로 빈공간 탐색
    for (int32 X = 0; X <= GridWidth - ItemSize.X; ++X)
    {
        for (int32 Y = 0; Y <= GridHeight - ItemSize.Y; ++Y)
        {
            const FIntPoint Candidate(X, Y);
            if (CanPlaceItemAt(Candidate, ItemSize))
            {
                OutGridPos = Candidate;
                return true;
            }
        }
    }
    return false;
}

bool UMEOInventoryComponent::TryAddItem(FMEOInventoryItemInstance& InOutItem)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || InOutItem.ItemBaseRowName.IsNone() || InOutItem.StackCount <= 0)
    {
        return false;
    }

    if (!InOutItem.InstanceId.IsValid())
    {
        InOutItem.InstanceId = FGuid::NewGuid();
        //  InOutItem는 존재하는데,InstanceId가 없는상황은 도데체 뭔상황인거지?
    }

    const int32 MaxStack = GetItemMaxStackSize(InOutItem.ItemBaseRowName);

    //  1.중첩 가능 아이템(화폐 오브 등)인 경우 기존 스택에 우선 병합
    if (MaxStack > 1)
    {
        for (FMEOInventoryItemInstance& Existing : InventoryItems)
        {
            if (Existing.ItemBaseRowName == InOutItem.ItemBaseRowName &&
                Existing.bIsCorrupted == InOutItem.bIsCorrupted &&
                Existing.StackCount < MaxStack)
            {
                const int32 SpaceLeft = MaxStack - Existing.StackCount; /// 최대 스텍에서 현재 스택을 빼서 남은 스택을 구함
                const int32 TransferAmount = FMath::Min(SpaceLeft, InOutItem.StackCount);   //  병합할양을 구함 단,남은공간이 최대 병합공간이라 Min을 사용(FMath는 전설이 맞아....)

                Existing.StackCount += TransferAmount;      //  현재 스텍에 넣을 스택을 추가함
                InOutItem.StackCount -= TransferAmount;     //  원래 넣을려 했던 스텍을 넣은양을 빼서 남겨놓음,근데 그게 0이면 남기질 않음

                if (InOutItem.StackCount <= 0)
                {
                    OnInventoryUpdated.Broadcast();
                    return true;                    //  <-남지 않았으니 그이후 남은수량은 계산하지 않음
                }
            }
        }
    }
    //  2.남은 수량을 새 2D 격자 슬룻에 배치
    const FIntPoint ItemSize = GetItemGridSize(InOutItem.ItemBaseRowName);
    FIntPoint FoundPos;
    if (!FindFirstAvailableSlot(ItemSize, FoundPos))    //  <- 이게 실패하는 경우는 도데체 뭐하는경우지? 배치할곳이 뭐 짠하고 차버렷나?
    {
        return false;
        //  그리고 이단계에서 false가 나버리면 남은 수량은 땅에다 버리는건가?
        //  그럼 이것을 사용하는 후속 코드에서 false가 나왔지만 InOutItem을 땅에 버릴려면 결국 InOutItem.StackCount -= TransferAmount를 알아야 하는거 아닌가?
    }

    InOutItem.GridPosition = FoundPos;
    InventoryItems.Add(InOutItem);
    OnInventoryUpdated.Broadcast();
    return true;

    //  true가 나온 상황이라면 모든 아이템이 처리가 된건가?
    //  넣을려는 아이템이 모두 인벤토리에 들어갔다는 상황인건가?
    //  그럼 남은 수량이 새 2D격자 슬룻을 찾지 못했을때는?
    //  스택을 한번 꽉채웠는데, 그다음 스택을 채울수잇는 공간이 없으면 땅에다 버려야하는데 그정보까지 지금 전달이 되는건가?

}

bool UMEOInventoryComponent::MoveInventoryItem(FGuid ItemInstanceId, FIntPoint TargetGridPos)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !ItemInstanceId.IsValid())
    {
        return false;
    }

    FMEOInventoryItemInstance* FoundItem = InventoryItems.FindByPredicate( //   FindByPredicate() 이거뭐임? 처음보는건데?
        [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.InstanceId == ItemInstanceId;
        });

    if (!FoundItem) // 음 Id를 가져왔는데 아이템은 아니네?
    {
        return false;
    }

    const FIntPoint ItemSize = GetItemGridSize(FoundItem->ItemBaseRowName);
    if (!CanPlaceItemAt(TargetGridPos, ItemSize, ItemInstanceId))   //  저런! 자리가 없군요? -> 나가
    {
        return false;
    }

    FoundItem->GridPosition = TargetGridPos;
    OnInventoryUpdated.Broadcast();
    return true;
}

bool UMEOInventoryComponent::EquipItemFromInventory(FGuid ItemInstanceId, EMEOEquipmentSlot TargetSlot)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !ItemInstanceId.IsValid() || TargetSlot == EMEOEquipmentSlot::None)
    {
        return false;
    }

    const int32 InvIndex = InventoryItems.IndexOfByPredicate(       //  <- IndexOfByPredicate이건 또 뭐야? 저건가?아이템의 정보를 넣기전에 "이거 있는거 맞아?" 라고 검사하고 넣는건가?
        [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.InstanceId == ItemInstanceId;
        });

    if (InvIndex == INDEX_NONE) //  <- 그러면 IndexOfByPredicate여기서 Entry.InstanceId == ItemInstanceId 가 같지않아서 false가 나버려서 INDEX_NONE이 된다는건가?
    {
        return false;
        //  그럼 이 ItemInstanceId의 의미는 무엇이지? 단순히 아이템을 찾는 ID의 성격을 넘는 존재인건가?
        //  그리고 여기서 false가 나서 오류표시를 해준다고 했을때 그걸 해주는곳은 어디일까?
        //  이걸 가지고있는게 캐릭터 이니깐 캐릭터에서 해주는건가?
        //  아 생각을 해보니간 이것도 그 MEOStatComponent도 캐릭터에 붙일거였지???
        //  나는 빡대가리인가?
    }

    FMEOInventoryItemInstance ItemToEquip = InventoryItems[InvIndex];
    if (!IsSlotCompatibleWithItem(ItemToEquip.ItemBaseRowName, TargetSlot))
    {
        return false;
    }

    //  보조무기(OffHand) 장착 시도 시, 주무기(MainHand)에 양손 무기가 장착되어 있으면 차단
    const EMEOEquipmentSlot PairedMainHand = GetPairedMainHandSlot(TargetSlot);
    if (PairedMainHand != EMEOEquipmentSlot::None)
    {
        if (const FMEOInventoryItemInstance* MainWeapon = EquippedItemsMap.Find(PairedMainHand))
        {
            if (MainWeapon->IsValid() && IsTwoHandedWeapon(MainWeapon->ItemBaseRowName))
            {
                return false;
            }
        }
    }

    //  주무기(MainHand)에 양손 무기 장착 시, 해당 세트의 보조 무기(OffHand)가 있으면 먼저 인벤토리로 헤제
    const EMEOEquipmentSlot PairedOffHand = GetPairedOffHandSlot(TargetSlot);
    if (PairedOffHand != EMEOEquipmentSlot::None && IsTwoHandedWeapon(ItemToEquip.ItemBaseRowName))
    {
        if (EquippedItemsMap.Contains(PairedOffHand))
        {
            if (!UnequipItemToInventory(PairedOffHand))
            {
                //  인벤토리 공간 부족으로 보조 무기를 헤제할 수 없으면 양손무기 장착 취소
                return false;
            }
        }
    }

    //  기존에 TargetSlot에 장착된 아이템이 있으면 교체(Swap)
    FMEOInventoryItemInstance PreviouslyEquipped;
    const bool bHadPreviousItem = EquippedItemsMap.RemoveAndCopyValue(TargetSlot, PreviouslyEquipped);

    //  인벤토리에서 새 장비 제거 (기본 장비 복귀 공간 계산을 위해 먼저 제거)
    InventoryItems.RemoveAt(InvIndex);

    if (bHadPreviousItem && PreviouslyEquipped.IsValid())
    {
        const FIntPoint PrevSize = GetItemGridSize(PreviouslyEquipped.ItemBaseRowName);
        FIntPoint ReturnPos;

        //  원래 위치에 들어갈 수 있으면 원위치, 아니면 첫 번째 빈 칸 탐색
        if (CanPlaceItemAt(ItemToEquip.GridPosition, PrevSize))
        {
            ReturnPos = ItemToEquip.GridPosition;
        }
        else if (!FindFirstAvailableSlot(PrevSize, ReturnPos))
        {
            //  공간 부족 시 롤백
            InventoryItems.Insert(ItemToEquip, InvIndex);
            EquippedItemsMap.Add(TargetSlot, PreviouslyEquipped);
            return false;
        }

        PreviouslyEquipped.GridPosition = ReturnPos;
        InventoryItems.Add(PreviouslyEquipped);
    }

    ItemToEquip.GridPosition = FIntPoint(-1, -1);
    EquippedItemsMap.Add(TargetSlot, ItemToEquip);

    SyncEquippedMapToReplicatedArray();
    NotifyStatsRecalculation();

    OnInventoryUpdated.Broadcast();
    OnEquipmentUpdated.Broadcast(TargetSlot);
    return true;
}

bool UMEOInventoryComponent::UnequipItemToInventory(EMEOEquipmentSlot Slot)
{
    if (!GetOwner() || !GetOwner()->HasAuthority()|| Slot == EMEOEquipmentSlot::None)
    {
        return false;
    }

    FMEOInventoryItemInstance* EquippedItem = EquippedItemsMap.Find(Slot);
    if (!EquippedItem || !EquippedItem->IsValid())
    {
        return false;
    }

    const FIntPoint ItemSize = GetItemGridSize(EquippedItem->ItemBaseRowName);
    FIntPoint FreePos;
    if (!FindFirstAvailableSlot(ItemSize, FreePos))
    {
        return false;
    }

    FMEOInventoryItemInstance MovingItem = *EquippedItem;
    MovingItem.GridPosition = FreePos;

    EquippedItemsMap.Remove(Slot);
    InventoryItems.Add(MovingItem);

    //  위에도 있던 내용인데,변경사항을 UI에 갱신하기 위해서 넣어둔게 맞네.
    SyncEquippedMapToReplicatedArray();
    NotifyStatsRecalculation();

    OnInventoryUpdated.Broadcast();
    OnEquipmentUpdated.Broadcast(Slot);


    return true;
}

void UMEOInventoryComponent::SwapWeaponSet()
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    ActiveWeaponSet = (ActiveWeaponSet == 1) ? 2 : 1;

    if (UMEOStatComponent* StatComp = GetOwner()->FindComponentByClass<UMEOStatComponent>())
    {
        StatComp->SetActiveWeaponSet(ActiveWeaponSet);
        //  이 플레이어 안에서 돌을 컴포넌트간 통신 조차도 인터페이스로 교체하려는 시도를 했엇지...
        //  가능하고 구현대 했는데, 할 이유는 없었던것 같다.....
        //  어차피 플레이어 안에서 돌건데,디커플링할 이유가 딱히없는거다.
    }

    if (UMEOPassiveTreeComponent* PassiveComp = GetOwner()->FindComponentByClass<UMEOPassiveTreeComponent>())
    {
        PassiveComp->SetActiveWeaponSet(ActiveWeaponSet);
    }

    NotifyStatsRecalculation();
    OnWeaponSetSwapped.Broadcast(ActiveWeaponSet);
}

bool UMEOInventoryComponent::ApplyCurrencyToItem(FGuid CurrencyInstanceId, FGuid TargetItemInstanceId)
{
    UWorld* World = GetWorld();
    if (!GetOwner() || !GetOwner()->HasAuthority() || !World || !CurrencyInstanceId.IsValid() || !TargetItemInstanceId.IsValid())
    {
        return false;
    }

    const int32 CurrencyIdx = InventoryItems.IndexOfByPredicate(
        [&CurrencyInstanceId](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.InstanceId == CurrencyInstanceId;
        });

    if (CurrencyIdx == INDEX_NONE || InventoryItems[CurrencyIdx].StackCount <= 0)   // InventoryItems[CurrencyIdx].StackCount가 0보다 작으면 그냥 아이템이 없는거 아니야?
    {
        return false;
    }

    //  대상 아이템 탐색 (인벤토리 내부 또는 장착 슬룻 양쪽 모두 지원)
    FMEOInventoryItemInstance* TargetItem = InventoryItems.FindByPredicate(
        [&TargetItemInstanceId](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.InstanceId == TargetItemInstanceId;
        });

    EMEOEquipmentSlot EquippedTargetSlot = EMEOEquipmentSlot::None;
    if (!TargetItem)
    {
        for (TPair<EMEOEquipmentSlot, FMEOInventoryItemInstance>& Pair : EquippedItemsMap)
        {
            if (Pair.Value.InstanceId == TargetItemInstanceId)
            {
                TargetItem = &Pair.Value;
                EquippedTargetSlot = Pair.Key;
                break;
                //  이게 무슨 말이지? 지금 오브를 바르려는 아이템의 키값과 밸류의 주소값을 지정하고 있는건가?
                //  EquippedItemsMap를 조회해서? 잠만 아니지,해당 아이템의 ID주소는 TargetItemInstanceId로 받아왔을거니깐
                //  EquippedItemsMap 장비 슬룻에 해당 ID를 조회하는건가?
                //  아! 여기는 TargetItem가 실패를 한 곳이닌깐, 즉 2D그리드 좌표에 있는 인벤토리에서 검색이 실패한거니깐?
                //  장착한 곳에 있나 없나를 찾는거구나????
                //  왜???? ID가 있으면 그 ID에 그냥 오브를 바르면 장땡인거 아니야?그게 인벤토리 안에 있고 장비칸 안에 있어야지 바를수있게 하는거야?
                //  그럼 이게 그 보관함(아직 추가 예정은 아니긴한데)같은데 잇으면,화폐 안바를꺼야?
                //  인벤토리 내부와 장착 슬룻에 있는지를 검사하는 이유가 무엇인지 궁금하네?
                //  막 그런거라도 있나?ID만 있으면 되니,플레이어가 핵을써서 인벤토리도 아닌,게임에서 감시가 아닌 데이터상 어딘가에서 오브를 지멋대로 바르고
                //  개사기 무기를 가져오는 그런 위험이 도사리고 잇으니깐 그러는건가???
                //  진짜뭐지?

                /*
                * 대답:
                멀티플레이어 서버 권한 검증입니다. 클라이언트가 FGuid만 변조해서
                월드 바닥에 떨어진 미획득 아이템이나 다른 플레이어의 장비를 개조하는 패킷 변조(Cheat)를 원천 차단하기 위해,
                반드시 해당 플레이어가 현재 소유 중인 인벤토리 배열 또는 장착 슬롯 맵에 존재하는 아이템인지 먼저 검증하는 구조입니다.
                */
            }
        }
    }
    if (!TargetItem || !TargetItem->IsValid() || TargetItem->bIsCorrupted)
    {
        return false;
    }

    UMEOEconomySubsystem* EconomySub = World->GetSubsystem<UMEOEconomySubsystem>();
    if (!EconomySub||!ItemBaseDataTable)
    {
        return false;
    }

    const FName CurrencyRowName = InventoryItems[CurrencyIdx].ItemBaseRowName;
    const FMEOItemBaseRow* CurrencyRow = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(
        CurrencyRowName, TEXT("ApplyCurrencyToItem"));

    if (!CurrencyRow)
    {
        return false;
    }

    const EMEOCraftingResult CraftResult = EconomySub->ApplyCurrencyOrb(
        *TargetItem,
        CurrencyRow->CurrencyType,
        AffixDataTable,
        ItemBaseDataTable
    );

    if (CraftResult != EMEOCraftingResult::Success)
    {
        return false;
    }

    //  크래프팅 성공 시 화폐 수량 1개 차감
    InventoryItems[CurrencyIdx].StackCount -= 1;
    if (InventoryItems[CurrencyIdx].StackCount <= 0)
    {
        InventoryItems.RemoveAt(CurrencyIdx);
    }

    //  장착 중인 장비에 오브를 바른 경우 스텟 즉시 재계산
    if (EquippedTargetSlot != EMEOEquipmentSlot::None)
    {
        SyncEquippedMapToReplicatedArray();
        NotifyStatsRecalculation();
        OnEquipmentUpdated.Broadcast(EquippedTargetSlot);
    }

    OnInventoryUpdated.Broadcast();
    return true;
}

void UMEOInventoryComponent::ExportInventoryForSave(TArray<FMEOInventoryItemInstance>& OutInventory, TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& OutEquipment) const
{
    OutInventory = InventoryItems;
    OutEquipment = EquippedItemsMap;
}

void UMEOInventoryComponent::RestoreInventoryFromSave(TArray<FMEOInventoryItemInstance>& InInventory, TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>& InEquipment)
{
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    InventoryItems.Empty();
    EquippedItemsMap = InEquipment;

    //  1. 이미 유효한 격자 좌표를 가진 기존 세이브 아이템 먼저 복원
    TArray<FMEOInventoryItemInstance> ItemNeddingPlacement;
    for (const FMEOInventoryItemInstance& Item : InInventory)
    {
        if (Item.GridPosition.X >= 0 && Item.GridPosition.Y >= 0)
        {
            InventoryItems.Add(Item);
        }
        else
        {
            ItemNeddingPlacement.Add(Item);
        }
    }

    //  2. (-1,-1)로 들어온 신규 시작 아이템은 TryAddItem으로 빈 칸 자동 배치
    for (FMEOInventoryItemInstance& NewItem : ItemNeddingPlacement)
    {
        TryAddItem(NewItem);
    }

    SyncEquippedMapToReplicatedArray();
    NotifyStatsRecalculation();

    OnInventoryUpdated.Broadcast();
    UE_LOG(LogTemp, Warning, TEXT("[InvRestore] InInv=%d | FinalInventoryItems=%d"),
        InInventory.Num(), InventoryItems.Num());
}

void UMEOInventoryComponent::SetItemDataTables(UDataTable* InItemBaseDataTable, UDataTable* InAffixDataTable)
{
    ItemBaseDataTable = InItemBaseDataTable;
    AffixDataTable = InAffixDataTable;

    if (GetOwner())
    {
        if (UMEOStatComponent* StatComp = GetOwner()->FindComponentByClass<UMEOStatComponent>())
        {
            StatComp->SetItemBaseDataTable(ItemBaseDataTable);
        }
    }
}

bool UMEOInventoryComponent::ConsumeItemByInstanceId(FGuid ItemInstanceId, FMEOInventoryItemInstance& OutConsumedItem)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || !ItemInstanceId.IsValid())
    {
        return false;
    }

    const int32 FoundIdx = InventoryItems.IndexOfByPredicate(
        [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
        {
            return Entry.InstanceId == ItemInstanceId;
        });

    if (FoundIdx == INDEX_NONE)
    {
        return false;
    }

    OutConsumedItem = InventoryItems[FoundIdx];
    InventoryItems.RemoveAt(FoundIdx);
    OnInventoryUpdated.Broadcast();
    return true;
}

void UMEOInventoryComponent::OnRep_InventoryItems()
{
    OnInventoryUpdated.Broadcast();
}

void UMEOInventoryComponent::OnRep_EquippedItems()
{
    RebuildEquippedMapFromReplicatedArray();
    OnEquipmentUpdated.Broadcast(EMEOEquipmentSlot::None);
}

void UMEOInventoryComponent::OnRep_ActiveWeaponSet()
{
    OnWeaponSetSwapped.Broadcast(ActiveWeaponSet);
}

void UMEOInventoryComponent::SyncEquippedMapToReplicatedArray()
{
    ReplicatedEquippedItems.Empty(EquippedItemsMap.Num());
    for (const TPair<EMEOEquipmentSlot, FMEOInventoryItemInstance>& Pair : EquippedItemsMap)
    {
        FMEOEquippedItemEntry Entry;
        Entry.Slot = Pair.Key;
        Entry.ItemInstance = Pair.Value;
        ReplicatedEquippedItems.Add(Entry);
    }
}

void UMEOInventoryComponent::RebuildEquippedMapFromReplicatedArray()
{
    EquippedItemsMap.Empty(ReplicatedEquippedItems.Num());
    for (const FMEOEquippedItemEntry& Entry : ReplicatedEquippedItems)
    {
        if (Entry.Slot != EMEOEquipmentSlot::None && Entry.ItemInstance.IsValid())
        {
            EquippedItemsMap.Add(Entry.Slot, Entry.ItemInstance);
        }
    }
}

void UMEOInventoryComponent::NotifyStatsRecalculation()
{
    AActor* OwnerActor = GetOwner();
    if (!OwnerActor)
    {
        return;
    }

    if (UMEOStatComponent* StatComp = OwnerActor->FindComponentByClass<UMEOStatComponent>())
    {
        if (ItemBaseDataTable)
        {
            StatComp->SetItemBaseDataTable(ItemBaseDataTable);
        }
        //  추후 PassiveTreeComponent 연동 시 활성 노드 배열 전달
        //  <-노드 배열 전달
        TArray<FName> ActivePassiveNodes;
        if (const UMEOPassiveTreeComponent* PassiveComp = OwnerActor->FindComponentByClass<UMEOPassiveTreeComponent>())
        {
            ActivePassiveNodes = PassiveComp->GetActivePassiveNodes();
        }

        StatComp->RecalculateAllStats(EquippedItemsMap, ActivePassiveNodes);
    }
}

FIntPoint UMEOInventoryComponent::GetItemGridSize(FName ItemBaseRowName) const
{
    if (ItemBaseDataTable && !ItemBaseRowName.IsNone())
    {
        if (const FMEOItemBaseRow* Row = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(ItemBaseRowName, TEXT("GetItemGridSize")))
        {
            return Row->GridSize;
        }
    }

    return FIntPoint(1, 1);

}

EMEOEquipmentSlot UMEOInventoryComponent::GetDefaultEquipSlotForItem(FName ItemBaseRowName) const
{
    if (!ItemBaseDataTable || ItemBaseRowName.IsNone())
    {
        return EMEOEquipmentSlot::None;
    }

    const FMEOItemBaseRow* Row = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(ItemBaseRowName, TEXT("GetDefaultEquipSlotForItem"));
    if (!Row)
    {
        return EMEOEquipmentSlot::None;
    }

    //  Dual Spec 활성 무기 세트 (1 또는 2)에 맞춰 주무기/보조무기 슬롯 자동 선택
    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::MainHand1 || Row->AllowedEquipSlot == EMEOEquipmentSlot::MainHand2)
    {
        return (ActiveWeaponSet == 2) ? EMEOEquipmentSlot::MainHand2 : EMEOEquipmentSlot::MainHand1;
    }

    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::OffHand1 || Row->AllowedEquipSlot == EMEOEquipmentSlot::OffHand2)
    {
        return (ActiveWeaponSet == 2) ? EMEOEquipmentSlot::OffHand2 : EMEOEquipmentSlot::OffHand1;
    }

    //  2. 반지: 좌측이 비었으면 좌측, 차 있고 우측이 비어있으면 우측 배정
    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::RingLeft || Row->AllowedEquipSlot == EMEOEquipmentSlot::RingRight)
    {
        if (!EquippedItemsMap.Contains(EMEOEquipmentSlot::RingLeft))
        {
            return EMEOEquipmentSlot::RingLeft;
        }
        if (!EquippedItemsMap.Contains(EMEOEquipmentSlot::RingRight))
        {
            return EMEOEquipmentSlot::RingRight;
        }
        return EMEOEquipmentSlot::RingLeft;
    }

    //  3. 호신부: 1->2->3 순서로 빈 슬룻 우선 배정
    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::Charm1 ||
        Row->AllowedEquipSlot == EMEOEquipmentSlot::Charm2 ||
        Row->AllowedEquipSlot == EMEOEquipmentSlot::Charm3)
    {
        if (!EquippedItemsMap.Contains(EMEOEquipmentSlot::Charm1)) return EMEOEquipmentSlot::Charm1;
        if (!EquippedItemsMap.Contains(EMEOEquipmentSlot::Charm2)) return EMEOEquipmentSlot::Charm2;
        if (!EquippedItemsMap.Contains(EMEOEquipmentSlot::Charm3)) return EMEOEquipmentSlot::Charm3;
        return EMEOEquipmentSlot::Charm1;
    }



    return Row->AllowedEquipSlot;
}

int32 UMEOInventoryComponent::GetItemMaxStackSize(FName ItemBaseRowName) const
{
    if (ItemBaseDataTable && !ItemBaseRowName.IsNone())
    {
        if (const FMEOItemBaseRow* Row = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(ItemBaseRowName, TEXT("GetItemMaxStackSize")))
        {
            return FMath::Max(1, Row->MaxStackSize);
        }
    }
    return 1;
}

bool UMEOInventoryComponent::IsTwoHandedWeapon(FName ItemBaseRowName) const
{
    if (ItemBaseDataTable && !ItemBaseRowName.IsNone())
    {
        if (const FMEOItemBaseRow* Row = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(ItemBaseRowName, TEXT("IsTwoHandedWeapon")))
        {
            return Row->bIsTwoHanded;
        }
    }
    return false;
}

bool UMEOInventoryComponent::IsSlotCompatibleWithItem(FName ItemBaseRowName, EMEOEquipmentSlot TargetSlot) const
{
    if (!ItemBaseDataTable || ItemBaseRowName.IsNone() || TargetSlot == EMEOEquipmentSlot::None)
    {
        return false;
    }

    const FMEOItemBaseRow* Row = ItemBaseDataTable->FindRow<FMEOItemBaseRow>(ItemBaseRowName, TEXT("IsSlotCompatibleWithItem"));
    if (!Row)
    {
        return false;
    }

    //  무기 세트는 1번/2번 슬룻 모두 허용
    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::MainHand1 || Row->AllowedEquipSlot == EMEOEquipmentSlot::MainHand2)
    {
        return(TargetSlot == EMEOEquipmentSlot::MainHand1 || TargetSlot == EMEOEquipmentSlot::MainHand2);
    }
    //  무기 세트는 1번/2번 슬룻 모두 허용
    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::OffHand1 || Row->AllowedEquipSlot == EMEOEquipmentSlot::OffHand2)
    {
        return(TargetSlot == EMEOEquipmentSlot::OffHand1 || TargetSlot == EMEOEquipmentSlot::OffHand2);
    }
    //  반지는 좌/우 슬룻 모두 혀용
    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::RingLeft || Row->AllowedEquipSlot == EMEOEquipmentSlot::RingRight)
    {
        return (TargetSlot == EMEOEquipmentSlot::RingLeft || TargetSlot == EMEOEquipmentSlot::RingRight);
    }

    //  호신부는 1~3번 슬룻 모두 허용
    if (Row->AllowedEquipSlot == EMEOEquipmentSlot::Charm1 ||
        Row->AllowedEquipSlot == EMEOEquipmentSlot::Charm2 ||
        Row->AllowedEquipSlot == EMEOEquipmentSlot::Charm3)
    {
        return (TargetSlot == EMEOEquipmentSlot::Charm1 ||
            TargetSlot == EMEOEquipmentSlot::Charm2 ||
            TargetSlot == EMEOEquipmentSlot::Charm3);
    }
    //  근데 호신부는 허리띠에 따라서 슬룻이 다열릴수도 있고 안열릴수도 있는건데?
    //  근데? 이거는 해당칸과 장착하는 칸이 같은 슬룻이라고 알려주는것이지,이걸로 데이터를 넣는건 아니잖아?
    //  인벤터리 장비칸에 TargetSlot 넣는다 X
    //  인벤토리 장비켄에 TargetSlot이 맞는칸인지 알려준다 O

    return Row->AllowedEquipSlot == TargetSlot;
}

EMEOEquipmentSlot UMEOInventoryComponent::GetPairedMainHandSlot(EMEOEquipmentSlot OffHandSlot) const
{
    if (OffHandSlot == EMEOEquipmentSlot::OffHand1) return EMEOEquipmentSlot::MainHand1;
    if (OffHandSlot == EMEOEquipmentSlot::OffHand2) return EMEOEquipmentSlot::MainHand2;
    return EMEOEquipmentSlot::None;
}

EMEOEquipmentSlot UMEOInventoryComponent::GetPairedOffHandSlot(EMEOEquipmentSlot MainHandSlot) const
{
    if (MainHandSlot == EMEOEquipmentSlot::MainHand1) return EMEOEquipmentSlot::OffHand1;
    if (MainHandSlot == EMEOEquipmentSlot::MainHand2) return EMEOEquipmentSlot::OffHand2;
    return EMEOEquipmentSlot::None;
}
