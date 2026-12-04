# Layer 3 (4부): 액티브·보조 젬 소켓 및 스킬 시전 파이프라인 컴포넌트 명세

## 1. 개요 (Overview)

- **클래스명:** `UMEOSkillComponent` (`UActorComponent` 상속)
- **소유 액터:** 플레이어 캐릭터 또는 `AMEOPlayerState`
- **핵심 역할:**
    - 데이터 테이블(`FMEOActiveSkillTableRow`, `FMEOSupportGemTableRow`) 기반 **액티브 스킬 젬(0~8번 슬롯) 및 직렬 보조 젬(최대 5링크) 소켓 관리**
    - 게임플레이 태그(`FGameplayTagContainer`) 기반 보조 젬 호환성(필수 태그·제외 태그·동적 부여 태그) 검증
    - **Layer 2 전투 서브시스템 통합 시전 파이프라인(`TryActivateSkill`):** 쿨타임 검증(`UMEOTimeSubsystem`), 보조 젬 배율 반영 자원/정신력(Spirit) 결제(`UMEOResourceSubsystem`), 최종 데미지 패킷 조립(`FMEODamagePacket`) 및 발동 이벤트 브로드캐스트
    - **메타 젬(Trigger) 자동 동기화:** 발동형 보조 젬 장착·해제 시 `UMEOTriggerSubsystem` 바인딩을 자동 등록/해제하고 조건 충족 시 즉시 자동 시전 실행

---

## 2. 네트워크 복제 및 아키텍처 설계

- **서버 권한(Server Authority) 검증:** 젬 장착·해제(`SocketActiveSkill`, `UnsocketActiveSkill`, `SocketSupportGem`, `UnsocketSupportGem`), 스킬 시전(`TryActivateSkill`), 트리거 발동(`ExecuteTriggeredSkill`), 세이브 복원(`RestoreSkillsFromSave`) 등 모든 상태 변경 메서드는 `GetOwner()->HasAuthority()`를 최우선으로 검사합니다.
- **리플리케이션 및 UI 이벤트 분리:**
    - 장착된 젬 구성 배열(`SocketedSkills`)과 활성 정신력 오라 슬롯 배열(`ActiveSpiritAuraSlots`)은 `ReplicatedUsing`을 통해 클라이언트에 복제되며, `OnRep` 콜백에서 UI 갱신 델리게이트를 브로드캐스트합니다.
- **Zero-Tick 설계:** `PrimaryComponentTick.bCanEverTick = false`로 설정하여 매 프레임 폴링을 배제하고, 입력·이벤트 구동 방식으로 동작합니다.

---

## 3. 데이터 테이블 구조체 및 프로퍼티·델리게이트 명세

### 3.1 마스터 데이터 테이블 행 (`MEOCombatTypes.h`)

스킬젬 예시:

![Path of Exile 2 Screenshot 2026.12.04 - 22.20.59.66.png](Path_of_Exile_2_Screenshot_2026.12.04_-_22.20.59.66.png)

보조젬 예시:

![Path of Exile 2 Screenshot 2026.12.04 - 22.21.12.24.png](Path_of_Exile_2_Screenshot_2026.12.04_-_22.21.12.24.png)

| 구조체명 | 테이블 용도 | 주요 필드 |
| --- | --- | --- |
| `FMEOActiveSkillTableRow` | 액티브 스킬 젬 정의 (`DT_ActiveSkills`) | `SkillTags`, `CostResourceType`, `BaseResourceCost`, `BaseCooldown`, `BaseCastSpeedMultiplier`, `bCanBeEvaded`, `BaseSpellDamage`, `WeaponDamageMultiplier`, `SkillConversionRules` |
| `FMEOSupportGemTableRow` | 보조 젬 정의 (`DT_SupportGems`) | `RequiredSkillTags`, `ExcludedSkillTags`, `CostMuliplier`, `GrantedSkillTags`, `MoreDamageMultiplier`, `AddedFlatDamage`, `AddedConversionRules`, `bIsMetaTrigger`, `TriggerCondition`, `TriggerChance`, `TriggerInternalCooldown`, `RequiredAccumulatedDamage` |

### 3.2 멤버 변수 (`MEOSkillComponent.h`)

| 변수명 | 타입 | 복제 여부 | 설명 |
| --- | --- | --- | --- |
| `MaxQuickSlots` | `int32` | - | 액티브 스킬 젬 장착 슬롯 최대 개수 (`0 ~ 8번`, 총 9개) |
| `MaxSupportLinksPerSkill` | `int32` | - | 액티브 스킬당 최대 연결 가능한 보조 젬 개수 (기본 `5`링크) |
| `ActiveSkillDataTable` | `TObjectPtr<UDataTable>` | - | 액티브 스킬 마스터 데이터 테이블 참조 |
| `SupportGemDataTable` | `TObjectPtr<UDataTable>` | - | 보조 젬 마스터 데이터 테이블 참조 |
| `SocketedSkills` | `TArray<FMEOSocketedSkillInstance>` | `ReplicatedUsing` | 슬롯별 장착된 액티브 스킬 ID, 젬 레벨, 연결된 보조 젬 목록 |
| `ActiveSpiritAuraSlots` | `TArray<int32>` | `ReplicatedUsing` | 현재 정신력(`Sprit`)을 영구 점유하여 활성화 중인 오라/버프 슬롯 목록 |

### 3.3 이벤트 델리게이트

| 델리게이트명 | 시그니처 | 용도 |
| --- | --- | --- |
| `OnSkillSlotUpdated` | `FOnMEOSkillSlotUpdated(int32 SkillSlotIndex)` | 액티브/보조 젬 장착·해제 및 복제 수신 시 스킬 슬롯 UI 갱신 |
| `OnSpiritAuraToggled` | `FOnMEOSpiritAuraToggled(int32 SkillSlotIndex, bool bIsActive)` | 정신력 오라/버프 On/Off 상태 변경 시 UI 활성 테두리 갱신 |
| `OnSkillExecuted` | `FOnMEOSkillExecuted(int32 Slot, FName SkillId, const FMEODamagePacket& Packet, AActor* Target, FVector Location)` | 캐릭터 애니메이션 몽타주 재생, 투사체 액터 스폰 또는 즉시 피격 판정 트리거 |

---

## 4. 핵심 기능 및 파이프라인 명세

### 4.1 태그 기반 보조 젬 호환성 검증 (`CanSocketSupportGem`)

태그 예시:

![Path of Exile 2 Screenshot 2026.12.04 - 22.23.48.11.png](Path_of_Exile_2_Screenshot_2026.12.04_-_22.23.48.11.png)

1. **기본 제약 검사:** 슬롯 유효성, 액티브 스킬 존재 여부, 최대 링크 수(`MaxSupportLinksPerSkill`) 초과 여부, 동일 보조 젬 중복 장착 여부를 검사합니다.
2. **동적 유효 태그 합집합(`EffectiveSkillTags`):** 대상 액티브 스킬의 `SkillTags`에 이미 연결되어 있는 보조 젬들의 `GrantedSkillTags`를 먼저 병합합니다. 이를 통해 선행 보조 젬이 부여한 속성(예: `Skill.Projectile` 부여)을 후속 보조 젬의 요구 조건으로 활용할 수 있습니다.
3. **요구/제외 태그 판정:** `EffectiveSkillTags.HasAll(RequiredSkillTags)` 충족 여부와 `EffectiveSkillTags.HasAny(ExcludedSkillTags)` 미보유 여부를 검증합니다.

### 4.2 스킬 시전 및 정신력 오라 토글 파이프라인 (`TryActivateSkill`)

![Path of Exile 2 Screenshot 2026.12.04 - 22.24.24.21.png](Path_of_Exile_2_Screenshot_2026.12.04_-_22.24.24.21.png)

1. **생존 및 쿨타임 검증:** `UMEOStatComponent::isDead()` 여부와 `UMEOTimeSubsystem::IsOnCooldown()`을 확인합니다.
2. **최종 자원 명세 산출 (`BuildSkillResourceCost`):** 젬 레벨당 기본 소모량 스케일(`+5%/Lv`), 연결된 모든 보조 젬의 `CostMuliplier` 누적 곱(`*=`), 캐릭터의 `Stat.ResourceCostReduction`을 반영한 `FMEOResourceCost`를 조립합니다.
3. **정신력(`EMEOResource::Sprit`) 오라 분기:**
    - 이미 `ActiveSpiritAuraSlots`에 등록된 슬롯이면 `UMEOResourceSubsystem::UnreserveSpirit()`을 호출해 점유를 해제(Off)합니다.
    - 비활성 상태이면 `ReserveSpirit()`으로 잔여 정신력을 검증·점유(On)합니다.
4. **일반 자원 차감 및 쿨타임 등록:** 마나·생명력·ES 소모 스킬은 `ValidateAndConsumeCost()`로 검증 후 `UMEOStatComponent::RestoreResources()`로 차감하고, `BaseCooldown > 0`인 경우 `Stat.CooldownRecovery`를 반영해 `StartCooldown()`을 호출합니다.
5. **데미지 패킷 조립 및 발동 (`BuildSkillDamagePacket`):** 젬 레벨 스케일(`+12%/Lv`)이 적용된 `BaseSpellDamage`와 `StatComp->GetCombatStatSnapshot()`, `GetAddedFlatDamagePool()`을 기반으로, 연결된 보조 젬들의 `GrantedSkillTags`, `AddedFlatDamage`, `AddedConversionRules`, `MoreDamageMultiplier` 누적 곱을 합산해 `OnSkillExecuted`를 브로드캐스트합니다.

### 4.3 메타 젬(Trigger) 자동 바인딩 동기화 (`SyncMetaTriggerBindingsForSlot`)

- 보조 젬 장착·해제 또는 세이브 복원(`RestoreSkillsFromSave`) 시 슬롯 내 `bIsMetaTrigger == true`인 보조 젬을 탐색하여 고유 `BindingId`(`Slot{Index}_{SupportName}_{ActiveName}`)로 `UMEOTriggerSubsystem::RegisterTriggerBinding()`에 등록합니다.
- `BeginPlay()`에서 구독한 `OnMetaSkillTriggered` 콜백(`HandleMetaSkillTriggered`)이 호출되면 `ExecuteTriggeredSkill()`을 통해 해당 액티브 스킬을 즉시 자동 발동합니다.

---

## 5. 구현 상세 Q&A (`MEOSkillComponent.cpp` & `MEOCombatTypes.h`)

### Q1. `BeginPlay()`의 `OnMetaSkillTriggered.AddDynamic(...)` 구독은 어떤 방향으로 동작하나요?

```cpp
if (UMEOTriggerSubsystem* TriggerSub = World->GetSubsystem<UMEOTriggerSubsystem>())
{
    TriggerSub->OnMetaSkillTriggered.AddDynamic(this, &UMEOSkillComponent::HandleMetaSkillTriggered);
}
```

- 발행자(Publisher)는 `UMEOTriggerSubsystem`, 구독자(Subscriber)는 `UMEOSkillComponent`입니다.
- 전투 중 치명타나 처치 조건이 충족되면 `UMEOTriggerSubsystem`이 `OnMetaSkillTriggered.Broadcast(CasterActor, SkillRowName, EventContext)`를 호출하고, 이를 구독해 둔 `HandleMetaSkillTriggered()`가 자동으로 실행되어 인자를 전달받습니다.

---

### Q2. `SetSkillDataTables()`를 `BeginPlay()`에 직접 넣지 않고 별도 세터 함수로 분리한 이유는 무엇인가요?

- 데이터 테이블 에셋(`DT_ActiveSkills`, `DT_SupportGems`) 참조를 C++ 코드에 하드코딩하지 않고, 캐릭터나 `AMEOPlayerState`의 블루프린트 초기화 단계에서 명시적으로 주입받도록 분리하기 위함입니다. 이를 통해 런타임 테이블 교체나 테스트 환경에서의 목(Mock) 데이터 테이블 주입이 용이해집니다.

---

### Q3. 액티브 스킬 슬롯(`0~8번`)과 전투 퀵슬롯(QuickSlot)은 어떻게 대응되며, `SocketActiveSkill` 실패 시 상태는 어떻게 되나요?

액티브 스킬 슬룻:

![image.png](image.png)

전투 퀵슬룻:

![Path of Exile 2 Screenshot 2026.12.04 - 20.02.06.08.png](Path_of_Exile_2_Screenshot_2026.12.04_-_20.02.06.08.png)

- **슬롯 개념 정의:** 본 아키텍처에서 `SocketedSkills`의 `SkillSlotIndex(0~8번)`는 **캐릭터 스킬 패널의 액티브 스킬 젬 장착 슬롯이자, 전투 화면 하단 퀵바(단축키 바인딩)와 1:1로 대응되는 통합 슬롯**입니다.
- **반환값(`bool`) 동작:** `SocketActiveSkill()`과 `UnsocketActiveSkill()`은 모든 권한·테이블·인덱스 검증을 통과한 최종 단계에서만 배열을 수정하고 `true`를 반환하므로, `false` 반환 시 기존 상태가 변경되지 않고 요청이 안전하게 거절됩니다.

---

### Q4. `CanSocketSupportGem()`에서 `FindRow`의 두 번째 인자(`TEXT("CanSocketSupportGem_Linked")`)와 `EffectiveSkillTags` 선행 병합의 의미는 무엇인가요?

```cpp
FGameplayTagContainer EffectiveSkillTags = ActiveRow->SkillTags;
for (const FName& LinkedSupportName : SlotEntry->LinkedSupportGemRowNames)
{
    if (const FMEOSupportGemTableRow* LinkedRow = SupportGemDataTable->FindRow<FMEOSupportGemTableRow>(
        LinkedSupportName, TEXT("CanSocketSupportGem_Linked")))
    {
        EffectiveSkillTags.AppendTags(LinkedRow->GrantedSkillTags);
    }
}
```

- **두 번째 인자(`ContextString`)의 역할:** `UDataTable::FindRow(RowName, ContextString)`에서 첫 번째 인자(`LinkedSupportName`)가 실제 테이블 검색 키이며, 두 번째 문자열은 행 탐색 실패 시 언리얼 출력 로그(Output Log)에 호출 위치를 기록하기 위한 디버그 식별자입니다.
- **태그 선행 병합 이유:** 선행 장착된 보조 젬이 액티브 스킬에 새로운 성질 태그(`GrantedSkillTags`, 예: 투사체화·광역화)를 부여할 수 있으므로, 현재까지의 유효 태그 합집합(`EffectiveSkillTags`)을 먼저 구성한 뒤 신규 보조 젬의 `RequiredSkillTags` 및 `ExcludedSkillTags`를 검증합니다.

---

### Q5. `BuildSkillDamagePacket()`에서 장착 장비와 패시브 트리의 피해 증가·스탯은 어느 경로로 합산되나요?

```cpp
OutDamagePacket.StatSnapShot = StatComp->GetCombatStatSnapshot();
OutDamagePacket.AddedFlatDamage = StatComp->GetAddedFlatDamagePool();
```

- 캐릭터의 착용 장비(`UMEOInventoryComponent`)와 활성 패시브 노드(`UMEOPassiveTreeComponent`)에서 오는 모든 합연산 증가(`IncreasedDamagePercent`), 키스톤 곱연산(`MoreDamageMultiplier`), 플랫 추가 피해(`AddedFlatDamagePool`), 치명타·저항 관통 수치는 이미 `UMEOStatComponent`에 집계되어 있습니다.
- 따라서 `UMEOSkillComponent`는 `StatComp`에서 최신 스냅샷을 그대로 가져온 뒤, **해당 슬롯에 직렬 연결된 보조 젬들의 추가 피해와 곱연산(`More`) 배율만을 추가로 누적 적용**하여 최종 패킷을 완성합니다.

---

### Q6. C++ 구조체(`FMEOSupportGemTableRow`)에도 생성자를 정의할 수 있나요?

```cpp
FMEOSupportGemTableRow()
{
    MoreDamageMultiplier.Physical = 1.0f;
    MoreDamageMultiplier.Fire = 1.0f;
    MoreDamageMultiplier.Cold = 1.0f;
    MoreDamageMultiplier.Lightning = 1.0f;
    MoreDamageMultiplier.Chaos = 1.0f;
}
```

- C++에서 `struct`와 `class`는 기본 접근 지정자만 `public`/`private`로 다를 뿐 문법적으로 동일하므로 기본 생성자를 정의할 수 있습니다. 곱연산 배율(`MoreDamageMultiplier`)은 초기값이 `0.0f`일 경우 전체 피해량이 `0`으로 소멸하므로, 데이터 테이블 행 생성 시 안전하게 `1.0f`로 초기화되도록 생성자를 활용했습니다.