# Layer 3-2: UMEOInventoryComponent 기술 명세서

## 1. 개요 (Overview)

- **클래스명:** `UMEOInventoryComponent` (`UActorComponent` 상속)
- **소유 액터:** 플레이어 캐릭터 또는 `AMEOPlayerState`
- **핵심 역할:**
    - Path of Exile 2 스타일의 **2D 격자(12×5) 공간 기반 인벤토리** 배치 및 AABB 충돌 검증
    - **Dual Spec(1번/2번 무기 세트)** 장비 착용·교체·양손 무기 제약 규칙 처리
    - 인벤토리 내 화폐 오브를 통한 **아이템 크래프팅 파이프라인** 중계 (`UMEOEconomySubsystem` 연동)
    - 장비/무기 세트 변경 시 `UMEOStatComponent` 스탯 재계산 트리거 및 세이브 데이터 직렬화 지원

## 2. 네트워크 복제 및 아키텍처 설계

- **서버 권한(Server Authority) 검증:** 아이템 추가(`TryAddItem`), 이동(`MoveInventoryItem`), 장착/해제, 무기 스왑, 화폐 사용 등 모든 상태 변경 메서드는 `GetOwner()->HasAuthority()`를 최우선으로 검사하여 클라이언트 변조 및 복사 버그를 차단합니다.
- **TMap 리플리케이션 우회 패턴:**
    - 언리얼 엔진의 리플리케이션은 `TMap` 직접 복제를 지원하지 않으므로, 서버에서 `EquippedItemsMap` 갱신 후 `SyncEquippedMapToReplicatedArray()`를 호출해 `TArray<FMEOEquippedItemEntry>`(`ReplicatedEquippedItems`)로 직렬화하여 복제합니다.
    - 클라이언트는 `OnRep_EquippedItems()` 수신 시 `RebuildEquippedMapFromReplicatedArray()`를 통해 로컬 조회용 `EquippedItemsMap`을 O(1) 해시 테이블로 재구축합니다.
- **Tick 비활성화:** `PrimaryComponentTick.bCanEverTick = false`로 설정하고, 모든 UI 및 하위 시스템 갱신은 이벤트 델리게이트 기반으로 동작합니다.

## 3. 주요 프로퍼티 및 델리게이트

### 3.1 멤버 변수 (`MEOInventoryComponent.h`)

| **변수명** | **타입** | **복제 여부** | **설명** |
| --- | --- | --- | --- |
| `GridWidth` / `GridHeight` | `int32` | - | 인벤토리 2D 격자 크기 (기본값: 가로 `12` × 세로 `5`)    |
| `ItemBaseDataTable` | `TObjectPtr<UDataTable>` | - | 마스터 아이템 베이스 테이블 (`FMEOItemBaseRow`)    |
| `AffixDataTable` | `TObjectPtr<UDataTable>` | - | 접사 풀 데이터 테이블 (`FMEOAffixTableRow`)    |
| `InventoryItems` | `TArray<FMEOInventoryItemInstance>` | `ReplicatedUsing` | 2D 격자 내 보관 중인 아이템 인스턴스 목록    |
| `ReplicatedEquippedItems` | `TArray<FMEOEquippedItemEntry>` | `ReplicatedUsing` | 네트워크 동기화용 장착 장비 배열    |
| `EquippedItemsMap` | `TMap<EMEOEquipmentSlot, FMEOInventoryItemInstance>` | - | 서버/클라이언트 고속 조회용 장비 슬롯 맵    |
| `ActiveWeaponSet` | `int32` | `ReplicatedUsing` | 현재 활성화된 Dual Spec 무기 세트 (`1` 또는 `2`)    |

### 3.2 이벤트 델리게이트

| **델리게이트명** | **시그니처** | **용도** |
| --- | --- | --- |
| `OnInventoryUpdated` | `FOnMEOInvCompUpdated()` | 인벤토리 격자 아이템 추가·이동·수량 변경 시 UI 갱신    |
| `OnEquipmentUpdated` | `FOnMEOEquipCompUpdated(EMEOEquipmentSlot ChangedSlot)` | 특정 장비 슬롯 착용·해제·변이 시 장비창 UI 갱신    |
| `OnWeaponSetSwapped` | `FOnMEOWeaponSetCompSwapped(int32 NewWeaponSetIndex)` | 1번 $\leftrightarrow$ 2번 무기 세트 전환 시 HUD 아이콘/스탯 갱신    |

## 4. 핵심 기능 및 알고리즘 명세

### 4.1 2D 격자 공간 관리 및 자동 배치

- **`CanPlaceItemAt(TopLeft, ItemSize, IgnoreInstanceId)`**
    1. 좌표 및 크기(`TopLeft + ItemSize`)가 `0 ~ GridWidth`, `0 ~ GridHeight` 경계 내에 있는지 검사합니다.
    2. `InventoryItems`를 순회하며 자기 자신(`IgnoreInstanceId`)을 제외한 기존 아이템들과 **2D AABB 사각형 겹침 검사**(`TopLeft.X < ExRight && NewRight > ExLeft && TopLeft.Y < ExBottom && NewBottom > ExTop`)를 수행합니다.
- **`FindFirstAvailableSlot(ItemSize, OutGridPos)`**
    - POE2 표준 방식대로 **좌측 열(`X: 0 → GridWidth`) 우선, 상단에서 하단(`Y: 0 → GridHeight`) 순**으로 순회하며 배치 가능한 첫 번째 좌표를 반환합니다.
- **`TryAddItem(InOutItem)`**
    1. `MaxStackSize > 1`(화폐/소모품)인 경우 동일 `ItemBaseRowName` 및 `bIsCorrupted` 상태를 가진 기존 스택에 남은 공간만큼 우선 병합하고 `InOutItem.StackCount`를 차감합니다.
    2. 잔여 수량이 남으면 `FindFirstAvailableSlot()`으로 빈 격자를 찾아 새 엔트리로 추가합니다. 공간 부족으로 `false` 반환 시에도 이미 병합된 수량만큼 `InOutItem.StackCount`가 감소되어 호출부(바닥 루팅 액터)에서 잔여분만 필드에 남길 수 있습니다.

### 4.2 장비 착용 및 양손 무기(Two-Handed) 규칙

- **`EquipItemFromInventory(ItemInstanceId, TargetSlot)`**
    - **슬롯 호환성 검증 (`IsSlotCompatibleWithItem`):** 주무기(`MainHand1/2`), 보조무기(`OffHand1/2`), 반지(`RingLeft/Right`), 호신부(`Charm1~3`)는 동일 그룹 내 교차 장착을 허용합니다.
    - **보조무기 장착 차단:** `OffHand1/2`에 장착 시도 시 페어링된 `MainHand1/2`에 양손 무기(`bIsTwoHanded == true`)가 장착되어 있으면 장착을 거부합니다.
    - **양손 무기 장착 시 보조무기 자동 해제:** `MainHand1/2`에 양손 무기 장착 시 해당 세트의 `OffHand1/2`에 기존 장비가 있다면 먼저 `UnequipItemToInventory()`로 인벤토리 빈 칸으로 내립니다. (인벤토리 공간이 부족하면 양손 무기 장착 전체를 취소합니다.)
    - **장비 교체(Swap) 및 롤백:** 대상 슬롯에 이미 장비가 있는 경우 새 장비가 있던 위치(또는 빈 슬롯)로 기존 장비를 복귀시키며, 복귀 공간이 부족하면 트랜잭션을 원상 복구합니다.

### 4.3 화폐 크래프팅 연동

- **`ApplyCurrencyToItem(CurrencyInstanceId, TargetItemInstanceId)`**
    1. 인벤토리에서 화폐 아이템(`CurrencyInstanceId`)을 검증하고, 대상 아이템(`TargetItemInstanceId`)을 인벤토리와 장착 슬롯(`EquippedItemsMap`) 양쪽에서 탐색합니다.
    2. `UMEOEconomySubsystem::ApplyCurrencyOrb()`를 호출하여 희귀도 및 접사 변이를 수행합니다.
    3. 성공 시 화폐 스택을 `1` 차감(0개 도달 시 슬롯 제거)하며, 장착 중인 장비에 직접 적용한 경우 즉시 `NotifyStatsRecalculation()`과 `OnEquipmentUpdated`를 호출해 캐릭터 전투 스탯에 실시간 반영합니다.

### 4.4 무기 세트 스왑 및 영속 저장

- **`SwapWeaponSet()`:** `ActiveWeaponSet`을 `1` $\leftrightarrow$ `2`로 토글하고 `UMEOStatComponent::SetActiveWeaponSet()` 및 `RecalculateAllStats()`를 호출해 활성 무기 세트 스탯과 Dual Spec 패시브 노드를 전환합니다.
- **`ExportInventoryForSave()` / `RestoreInventoryFromSave()`:** `FMEOSaveGameData`의 `SavedInventory` 및 `SavedEquipment`와 1:1 직렬화/역직렬화를 수행합니다.

### 5. `MEOInventoryComponent.cpp` QnA

- **Q. `bOverlapsX`, `bOverlapsY`는 기존 아이템의 X/Y 값과 비교하는 건가요?**
    
    ```jsx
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
    ```
    
    - 네, 맞습니다. 2D 격자에서 두 사각형이 겹치는지 판별하는 표준 AABB(Axis-Aligned Bounding Box) 공식입니다. "새 아이템의 왼쪽 끝이 기존 아이템의 오른쪽 끝보다 왼쪽에 있고(`TopLeft.X < ExRight`), 새 아이템의 오른쪽 끝이 기존 아이템의 왼쪽 끝보다 오른쪽에 있으면(`NewRight > ExLeft`) X축이 겹친다"는 뜻이며, X축과 Y축이 동시에 겹치면 충돌(`false`)로 판정합니다.
- **Q. `CanPlaceItemAt()`은 어디서 호출하나요? 마우스 커서 UI에서 쓰나요?**
    - UI(마우스 드래그 하이라이트)와 **서버(`MoveInventoryItem`, `EquipItemFromInventory` 등)** 양쪽에서 모두 호출합니다. UI에서는 마우스를 올린 칸이 초록색(배치 가능)인지 빨간색(불가)인지 표시할 때 쓰고, 실제 내려놓을 때는 서버가 치트 방지용으로 한 번 더 검증합니다.
- **Q. `InOutItem`은 존재하는데 `InstanceId`가 없는 상황은 어떤 경우인가요?**
    
    ```jsx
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
        ......
     }
    ```
    
    - 몬스터 드랍이 아니라 **퀘스트 완료 보상, NPC 상점 구매, 디버그 치트 명령어, 세이브 데이터 마이그레이션** 등 코드에서 `FMEOInventoryItemInstance` 구조체만 새로 선언해서 `TryAddItem()`에 넘길 때를 대비한 안전장치입니다. ID가 비어있으면 인벤토리에 들어가는 순간 고유 `FGuid`를 자동 발급해 줍니다.
- **Q. `TryAddItem()`에서 일부만 스택에 합쳐지고 공간이 꽉 차서 `false`가 나면 남은 수량은 어떻게 되나요?**
    
    ```jsx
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
    ```
    
    - 매개변수가 참조(`FMEOInventoryItemInstance& InOutItem`)로 되어 있기 때문에, 예를 들어 10개 중 6개가 기존 스택에 합쳐진 뒤 빈 칸이 없어 `false`를 반환하면 **호출한 쪽이 들고 있는 `InOutItem.StackCount` 자체가 4로 줄어든 상태**가 됩니다. 따라서 바닥 루팅 액터는 `false`를 받으면 액터를 파괴하지 않고 남은 4개만 바닥에 그대로 유지하면 됩니다.
- **Q. `FindByPredicate`와 `IndexOfByPredicate`는 무엇인가요?**
    
    ```jsx
        FMEOInventoryItemInstance* FoundItem = InventoryItems.FindByPredicate( //   FindByPredicate() 이거뭐임? 처음보는건데?
            [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
            {
                return Entry.InstanceId == ItemInstanceId;
            });
    ```
    
    ```jsx
        const int32 InvIndex = InventoryItems.IndexOfByPredicate(       //  <- IndexOfByPredicate이건 또 뭐야? 저건가?아이템의 정보를 넣기전에 "이거 있는거 맞아?" 라고 검사하고 넣는건가?
            [&ItemInstanceId](const FMEOInventoryItemInstance& Entry)
            {
                return Entry.InstanceId == ItemInstanceId;
            });
    ```
    
    - 언리얼 `TArray`의 조건 검색 함수입니다. 구조체 전체가 아니라 내부의 특정 멤버(`Entry.InstanceId == ItemInstanceId`)만 비교해서 찾을 때 쓰며, 못 찾으면 `FindByPredicate`는 `nullptr`을, `IndexOfByPredicate`는 `INDEX_NONE(-1)`을 반환합니다.
- **Q. `ItemInstanceId`의 의미와 실패 시 오류 표시는 어디서 하나요?**
    - `ItemBaseRowName`이 "무슨 종류의 아이템인가(예: 철검)"라면, `ItemInstanceId`는 **"세상에 단 하나뿐인 그 무기 개체"를 식별하는 주민등록번호**입니다 (복사 버그 방지 및 개별 접사 추적용).
    - 실패(`false`) 시 오류 메시지나 경고음 출력은 `PlayerController`의 Client RPC를 통해 **HUD/UI 위젯**에서 띄우는 것이 정석입니다.
- **Q. `StackCount <= 0`이면 원래 없는 아이템 아닌가요?**
    - 맞습니다. 마지막 1개를 소모한 직후 배열에서 `RemoveAt`이 누락되거나 비정상 패킷으로 수량이 0인 엔트리가 남아있는 엣지 케이스를 걸러내는 방어 코드입니다.
- **Q. `ApplyCurrencyToItem()`에서 `FGuid`만 있으면 되지 왜 인벤토리와 장착 슬롯을 둘 다 뒤지나요?**
    
    ```jsx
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
                }
            }
        }
    ```
    
    - `FGuid`는 단순한 ID 숫자일 뿐 데이터 본체가 아니므로, 서버 메모리에 실제로 저장된 `FMEOInventoryItemInstance*`의 실제 메모리 주소(포인터)를 찾아야 수치를 고칠 수 있기 때문입니다. 동시에 "클라이언트가 보낸 ID가 정말 이 플레이어가 소유한 가방이나 장착창 안에 있는 아이템이 맞는가?"를 검증하여 남의 아이템이나 존재하지 않는 아이템을 변조하는 핵을 차단하는 역할도 합니다. (추후 보관함(Stash)이 추가되면 보관함 배열도 검색 대상에 추가하면 됩니다.)
- **Q. 호신부(Charm) 슬롯은 허리띠 옵션에 따라 열리는 개수가 다른데 `IsSlotCompatibleWithItem()`에서 1~3을 다 허용해도 되나요?**
    
    ```jsx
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
    
    ```
    
    - 주석에 적어주신 판단이 100% 정확합니다. `IsSlotCompatibleWithItem()`은 "이 아이템이 해당 슬롯 타입에 들어갈 수 있는 종류인가?"만 판별하는 함수입니다. "현재 장착한 허리띠 때문에 Charm2, Charm3 슬롯이 잠겨 있는가?"는 추후 `EquipItemFromInventory()` 상단에 허리띠의 활성 호신부 슬롯 수를 확인하는 조건문으로 추가하시면 깔끔하게 분리됩니다.