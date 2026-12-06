# Layer 4 (2부): 플레이어 캐릭터 및 세션·입력 통합 파이프라인 명세

## 1. 개요 (Overview)

* **클래스명:** `AMEOPlayerCharacter` (`AMEOCharacterBase` 상속)
* **연동 핵심 클래스:** `AMEOPlayerState` (세션 SSOT), `AMEOPlayerController` (입력·RPC), `UMEOAilmentSubsystem` (DoT 정산)
* **핵심 역할:**
  * 베이스(`AMEOCharacterBase`)의 `StatComponent`·`SkillComponent`에 더해 플레이어 전용 **`UMEOInventoryComponent`**와 **`UMEOPassiveTreeComponent`**를 내장하여 **4대 Layer 3 컴포넌트 통합 운용**
  * 캐릭터 스폰·리스폰 시 `AMEOPlayerState`로부터 세션 영속 데이터를 복원(`InitializeFromPlayerState`)하고, 인벤토리·패시브·스킬·사망 이벤트 발생 시 즉시 역백업(`BackupStateToPlayerState`)하는 **양방향 동기화 파이프라인** 구축
  * `AMEOPlayerController`의 서버 권한 검증 RPC(`Server_RequestSkillCast`, `Server_RequestDodgeRoll`, `Server_RequestWeaponSwap`)를 수신해 실제 월드 액션으로 집행
  * 구르기(Dodge Roll) 추진력, 무적 프레임(`i-Frame`) 타이머 및 광역(AoE) 피격 예외 처리

---

## 2. 아키텍처 설계 및 수명주기 분리

```text
[Client Input] AMEOPlayerController (20Hz RPC 스로틀링 / 0.2s 선입력 버퍼)
       │  Server_RequestSkillCast / DodgeRoll / WeaponSwap
       ▼
[Server Pawn]  AMEOPlayerCharacter
       ├── UMEOStatComponent        (공용: 전투 스냅샷 · 생명력/마나/ES 풀)
       ├── UMEOSkillComponent       (공용: 젬 소켓 · 쿨타임/자원 결제 · 패킷 조립)
       ├── UMEOInventoryComponent   (전용: 12×5 2D 격자 · Dual Spec 장비 · 크래프팅)
       └── UMEOPassiveTreeComponent (전용: 패시브 트리 그래프 · Dual Spec 분기 포인트)
               ▲                │
   InitializeFromPlayerState()  │ BackupStateToPlayerState()
               │                ▼
[Session SSOT] AMEOPlayerState (사망·리스폰 시 데이터 보존 & UI 네트워크 복제)
```

* **캐릭터 수명주기와 영속 데이터 분리:** 캐릭터 사망 후 파괴되거나 리스폰되더라도 보유 아이템·장비·패시브 노드·스킬 젬 구성을 잃지 않도록, 모든 변경 이벤트와 사망 직전(`HandleDeath`)에 `AMEOPlayerState`로 데이터를 동기화합니다.
* **레벨 전환 및 디스크 영속성 연계:** 세션 내 실시간 복제 및 부활 보존은 `AMEOPlayerState`가 담당하고, 맵(레벨) 전환 및 종료 시에는 `MEOGameInstance`와 `MEOSaveGame`이 `PlayerState` 데이터를 직렬화하여 영속성을 유지합니다.

---

## 3. 프로퍼티 및 주요 API 명세 (`MEOPlayerCharacter.h`)

### 3.1 플레이어 전용 컴포넌트 및 데이터 테이블

| 멤버명 | 타입 | 설명 |
| :--- | :--- | :--- |
| `InventoryComponent` | `TObjectPtr<UMEOInventoryComponent>` | 2D 격자(12×5) 인벤토리, 장비 착용·교체, 화폐 크래프팅 관리 |
| `PassiveTreeComponent` | `TObjectPtr<UMEOPassiveTreeComponent>` | 패시브 스킬 트리 그래프 연결성 검증 및 Dual Spec 포인트 배분 |
| `ItemBaseDataTable` | `TObjectPtr<UDataTable>` | 아이템 원형(크기, 허용 슬롯, 기본 스탯) 마스터 데이터 테이블 |
| `AffixDataTable` | `TObjectPtr<UDataTable>` | 접두·접미 옵션 풀 및 티어별 수치 범위 마스터 데이터 테이블 |
| `PassiveDataTable` | `TObjectPtr<UDataTable>` | 패시브 노드 ID, 스탯 보너스, 인접 연결 그래프 데이터 테이블 |
| `ActiveSkillDataTable` | `TObjectPtr<UDataTable>` | 액티브 스킬 태그, 자원 소모량, 기본 피해 배율 데이터 테이블 |
| `SupportGemDataTable` | `TObjectPtr<UDataTable>` | 보조 젬 요구/제외 태그, 배율 및 메타 트리거 데이터 테이블 |

### 3.2 구르기(Dodge Roll) 파라미터

| 멤버명 | 타입 | 기본값 | 설명 |
| :--- | :--- | :---: | :--- |
| `DodgeRollImpulse` | `float` | `1200.0f` | 구르기 발동 시 `LaunchCharacter`로 가해지는 수평 이동 추진력 |
| `DodgeRollDuration` | `float` | `0.45f` | 구르기 전체 동작 유지 시간 (동작 중 추가 스킬 시전·스왑 제한) |
| `DodgeIFrameDuration` | `float` | `0.27f` | 구르기 초반 무적 프레임(`i-Frame`) 지속 시간 (전체 동작의 약 60%) |
| `bIsDodgeRolling` | `bool` | `false` | 현재 구르기 동작 수행 여부 플래그 |
| `bHasDodgeIFrames` | `bool` | `false` | 현재 투사체·직격 회피 무적 판정 활성화 여부 플래그 |

### 3.3 핵심 메서드 파이프라인

| 메서드명 | 호출 주체 | 역할 |
| :--- | :--- | :--- |
| `InitializeFromPlayerState` | `AMEOPlayerState::SyncDataToCharacter` / `BeginPlay` | `PlayerState`의 인벤토리·장비·패시브·스킬 데이터를 4대 컴포넌트로 복원 후 통합 스탯 재계산 |
| `BackupStateToPlayerState` | 컴포넌트 변경 델리게이트 / `HandleDeath` | 4대 컴포넌트의 최신 상태를 `PlayerState`에 직렬화하여 네트워크 복제 트리거 |
| `ExecuteSkillCastFromController` | `AMEOPlayerController::Server_RequestSkillCast` | 마우스 커서 목표 방향으로 캐릭터를 회전시킨 뒤 `SkillComponent->TryActivateSkill()` 실행 |
| `ExecuteDodgeRoll` | `AMEOPlayerController::Server_RequestDodgeRoll` | 입력 방향으로 회전 및 추진력 적용 후 `i-Frame`·종료 타이머 가동 |
| `ExecuteWeaponSwap` | `AMEOPlayerController::Server_RequestWeaponSwap` | 1번 $\leftrightarrow$ 2번 무기 세트 전환 및 패시브 트리 분기·전투 스탯 원자적 재계산 |

---

## 4. Layer 1·2·3 통합 연동 내역

### 4.1 `AMEOPlayerState` $\leftrightarrow$ `AMEOPlayerCharacter` 양방향 동기화

* `AMEOPlayerState::SyncDataToCharacter(APawn* TargetCharacter)`에서 `AMEOPlayerCharacter`로 캐스팅하여 `InitializeFromPlayerState(this)`를 호출합니다.
* `AMEOPlayerCharacter`는 `BeginPlay()`에서 `OnInventoryUpdated`, `OnEquipmentUpdated`, `OnWeaponSetSwapped`, `OnPassiveNodeAllocated`, `OnPassiveNodeRefunded`, `OnSkillSlotUpdated` 델리게이트를 구독해 변경 발생 시 즉시 `BackupStateToPlayerState()`를 수행합니다.

### 4.2 `AMEOPlayerController` 서버 RPC 실행 연결

* `Server_RequestSkillCast_Implementation` $\rightarrow$ `PlayerChar->ExecuteSkillCastFromController(SkillSlotIndex, TargetLocation, TargetActor)`
* `Server_RequestDodgeRoll_Implementation` $\rightarrow$ `PlayerChar->ExecuteDodgeRoll(RollDirection)`
* `Server_RequestWeaponSwap_Implementation` $\rightarrow$ `PlayerChar->ExecuteWeaponSwap()`

### 4.3 `UMEOAilmentSubsystem` DoT 틱 데미지 차감 연동

* `UMEOAilmentSubsystem::ExcuteDoTTickDamage()`에서 `AMEOCharacterBase::GetStatComponent()`를 조회하여 0.25초 주기마다 누적된 DoT 피해를 반영합니다.
* **출혈(Bleed)**은 에너지 보호막(ES)을 우회하여 생명력을 직접 차감하며, **점화(Ignite) 및 중독(Poison)**은 잔여 ES를 우선 소모한 뒤 초과분만 생명력에서 차감합니다.

---

## 5. 구현 상세 Q&A (`MEOPlayerCharacter.cpp` & 연동 계층)

### Q1. 세션 데이터 보존소를 `GameInstance`가 아닌 `AMEOPlayerState`로 설계한 이유는 무엇인가요?

* `GameInstance`는 로컬 클라이언트의 메모리에만 존재하며 네트워크 복제(Replication)를 지원하지 않는 반면, `AMEOPlayerState`는 **서버 권한으로 관리되면서 모든 클라이언트에 자동 복제되는 세션 내 영속 액터**입니다.
* 따라서 한 맵(세션) 안에서 캐릭터 액터가 사망·파괴되었다가 부활할 때는 `AMEOPlayerState`가 단일 원본(SSOT) 역할을 수행하고, 다른 맵으로 이동하거나 게임을 종료할 때만 `PlayerState`의 데이터를 `MEOGameInstance` 및 `MEOSaveGame`으로 넘겨 저장하는 2단 구조를 채택했습니다.

---

### Q2. `AMEOPlayerCharacter`의 `HandleWeaponSetSwapped` / `HandlePassiveNodeChanged` / `HandleSkillSlotUpdated` 콜백 본문이 간결한 이유는 무엇인가요?

```cpp
void AMEOPlayerCharacter::HandlePassiveNodeChanged(FName NodeId, int32 WeaponSetIndex)
{
    if (StatComponent && InventoryComponent && PassiveTreeComponent)
    {
        StatComponent->RecalculateAllStats(
            InventoryComponent->GetEquippedItemsMap(),
            PassiveTreeComponent->GetActivePassiveNodes()
        );
    }
    BackupStateToPlayerState();
}
```

* 스탯 집계 로직은 `UMEOStatComponent`에, 그래프 연결성 검증은 `UMEOPassiveTreeComponent`에, 메타 트리거 동기화는 `UMEOSkillComponent`에 이미 캡슐화되어 있으며, UI 위젯 역시 각 컴포넌트의 델리게이트를 직접 구독합니다.
* `AMEOPlayerCharacter`는 컴포넌트 간 스탯 재계산 순서를 조율하고 `PlayerState` 백업을 트리거하는 **중재자(Mediator)** 역할만 담당하므로 결합도가 낮고 간결하게 유지됩니다.

---

### Q3. 구르기(`ExecuteDodgeRoll` / `ReceiveDamagePacket`)의 무적 판정과 포위 리스크는 어떻게 설계되었나요?

* 구르기 시전 시 전체 동작 시간(`DodgeRollDuration = 0.45s`) 중 초반 `60%`(`DodgeIFrameDuration = 0.27s`) 동안만 `bHasDodgeIFrames = true`가 활성화되어 투사체 및 직격 타격을 회피합니다.
* 몬스터에게 완전히 포위되었을 때 무한 구르기로 적을 통과해 빠져나가는 악용을 방지하기 위해 몬스터 캡슐 충돌(`ECC_Pawn`)을 무시하지 않으며, 광역(`Skill.AoE`) 판정은 무적 프레임을 무시하고 피격되도록 확장할 수 있는 구조를 갖추었습니다.
```

---

### `README.md` 업데이트 내역

기존 `README.md`의 **1. 시스템 아키텍처 및 기술 명세 (Docs)** 및 **2. C++ 소스 코드 구조** 섹션에 `Layer 4 (2부)` 항목만 추가해 주시면 됩니다:

```markdown:README.md 업데이트 스니펫:README.md
* **[Layer 4 (2부): 플레이어 캐릭터 및 세션·입력 통합 파이프라인 명세](./Docs/Layer_4_(2부)_플레이어_캐릭터_및_세션·입력_통합_파이프라인_명세.md)**
  * `AMEOPlayerCharacter`: 4대 Layer 3 컴포넌트(`Stat`, `Skill`, `Inventory`, `PassiveTree`) 통합 운용 및 `AMEOPlayerState` 양방향 동기화
  * `AMEOPlayerController` 서버 RPC 실행 연동, 구르기 `i-Frame` 회피 파이프라인 및 `UMEOAilmentSubsystem` DoT 틱 데미지 차감 연결
```

명세서 업로드 후 바로 **Layer 4 (3부): 투사체 액터(`AMEOProjectileBase`) 및 `UMEOPoolingSubsystem` 오브젝트 풀링 연동**으로 넘어가실까요?