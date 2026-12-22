# 개발 기록 (입력 & HUD 타겟 프레임)

- **작성일:** 2026-12-22
- **작업 범위:**
    1. `LMB` 상호작용 우선 분기 및 원거리 아이템 자동 접근 루팅
    2. `IA_Skill` 입력 액션 정리 및 단축키/스킬 메뉴 슬롯 분리
    3. 상단 중앙 몬스터 타겟 프레임(`WBP_MonsterInfo`) 구현 및 표시 우선순위 연동

---

## 1. [Input/Combat] LMB 상호작용 우선 분기 & 자동 접근 루팅

### 구현 내용

- **상호작용 우선 판정:** `IA_Interact`(F키) 바인딩을 분리하고, `HandleSkillSlotInput(0)`(좌클릭) 진입 시 커서 아래 액터가 `AMEOLootItemActor`인지 우선 검사
- **원거리 자동 접근 루팅:** 사거리(`InteractApproachRange = 200.0f`) 이내면 즉시 `RequestInteract()`, 밖이면 `PendingInteractTarget`에 등록 후 `PlayerTick()`의 `UpdatePendingInteractMove()`에서 `AddMovementInput()`으로 접근 → 사거리 도달 시 `Server_RequestInteract()` 호출
- **캔슬 처리:** 이동(`Input_Move`), 구르기(`RequestDodgeRoll`), 다른 스킬 입력(`HandleSkillSlotInput`) 시 `CancelPendingInteractMove()` 호출로 즉시 해제

### 수정 파일

- `MEOPlayerController.h` / `MEOPlayerController.cpp`
    - `HandleSkillSlotInput()`, `UpdatePendingInteractMove()`, `CancelPendingInteractMove()`
    - `Input_Move()`, `RequestDodgeRoll()`, `PlayerTick()`

### 동작 흐름 (Mermaid)

```mermaid
flowchart TD
    A[LMB 입력 / SlotIndex == 0] --> B[GetActorUnderCursor]
    B --> C{AMEOLootItemActor?}
    C -- No --> D[CancelPendingInteractMove]
    D --> E[Cast CombatTarget]
    E --> F[RequestSkillCast]
    C -- Yes --> G{거리 <= 200.0f?}
    G -- Yes --> H[CancelPendingInteractMove]
    H --> I[RequestInteract]
    G -- No --> J[PendingInteractTarget 등록]
    J --> K[PlayerTick: AddMovementInput]
    K --> L{이동 / 구르기 / 타 스킬 입력?}
    L -- Yes --> M[CancelPendingInteractMove]
    L -- No --> N{사거리 <= 200.0f?}
    N -- Yes --> O[Server_RequestInteract & 해제]
    N -- No --> K
```

## 2. [Input] IA_Skill 입력 액션 정리 및 바인딩

### 구현 내용

- **단축키 7칸 / 스킬 메뉴 9칸 분리:** 오라·메타 트리거용 스킬은 단축키 없이 스킬 메뉴(`0~8번`)에 장착 가능하도록 C++ 구조 유지, 실제 핫바 단축키만 7칸(`0~6번`)으로 정리
- **`IMC_MEODefault` 정리:** `IA_Interact`(F키) 제거, `IA_Skill_0 ~ 6` 매핑 완료
- **`WBP_SkillBar` 정리:** `BindWidget` 안전성 유지를 위해 `SkillSlot_7`, `SkillSlot_8`(C/V)은 삭제하지 않고 `Collapsed` 처리

| **인덱스** | **Input Action** | **키** | **비고** |
| --- | --- | --- | --- |
| `0` | `IA_Skill_0` | `LMB` | 상호작용 우선 분기 |
| `1` | `IA_Skill_1` | `MMB` |  |
| `2` | `IA_Skill_2` | `RMB` |  |
| `3` | `IA_Skill_3` | `Q` |  |
| `4` | `IA_Skill_4` | `E` |  |
| `5` | `IA_Skill_5` | `R` |  |
| `6` | `IA_Skill_6` | `F` | 기존 `IA_Interact` 대체 |
| `7~8` | *(미할당)* | - | 오라 / 메타 트리거 전용 슬롯 |

### 검증 결과

- `F` 슬롯에 장착된 `Skill_Fireball` 정상 시전, 마나 차감 및 쿨타임 UI 갱신 확인

## 3. [UI] 상단 중앙 몬스터 타겟 프레임 (`WBP_MonsterInfo`)

### 설계 및 구현

- **위젯 분리:** `UMEOMainHUDWidget`의 책임을 유지하기 위해 몬스터 정보 표시 전담 `UMEOMonsterInfoWidget` 신설 (등급별 색상, 이름/레벨, HP/ES 게이지, 추후 Affix/디버프 아이콘용 컨테이너 `AffixIconBox` / `DebuffIconBox` 배치)
- **델리게이트 관리:** 대상 변경 시 `UnbindCurrentMonster()`에서 `RemoveDynamic`으로 기존 `OnHealthChanged`, `OnEnergyShieldChanged` 해제 후 신규 대상 바인딩
- **표시 우선순위 (`ResolveTargetMonsterForHUD`):**
    1. **마우스 호버 대상** (살아있는 `AMEOMonsterBase`)
    2. **최근 타격 대상** (`4.0초` 유지, 사망 시 즉시 해제)
    3. **보스 고정 바** (`UniqueBoss` 호버/타격 시 전투 중 고정, 사망 시 해제)
- **독립 카메라 구조 대응:** `AMEOCharacterBase::NotifyMonsterHitToController()`에서 `InstigatorPawn->GetController()`가 `nullptr`일 경우 `GetWorld()->GetFirstPlayerController()`로 폴백 처리

### 신규/수정 파일

- `MEOMonsterInfoWidget.h` / `MEOMonsterInfoWidget.cpp` (신규)
- `MEOHUD.cpp` (`SetTargetMonsterInfo` → `MainHUD->SetTargetMonsterInfo` 위임)
- `MEOMainHUDWidget.h` / `MEOMainHUDWidget.cpp` (`MonsterInfoWidget` 연결)
- `MEOPlayerController.h` / `MEOPlayerController.cpp` (`ResolveTargetMonsterForHUD`, `NotifyMonsterHit`)
- `MEOCharacterBase.h` / `MEOCharacterBase.cpp` (`NotifyMonsterHitToController`)
- `WBP_MonsterInfo` / `WBP_MainHUD` (상단 중앙 배치)

### 데이터 흐름 및 우선순위 (Mermaid)

```mermaid
sequenceDiagram
    participant PC as AMEOPlayerController
    participant HUD as AMEOHUD
    participant Main as UMEOMainHUDWidget
    participant Info as UMEOMonsterInfoWidget
    participant Stat as UMEOStatComponent

    PC->>PC: PlayerTick() → GetActorUnderCursor()
    PC->>PC: ResolveTargetMonsterForHUD(Hovered, DeltaTime)
    PC->>HUD: SetTargetMonsterInfo(ResolvedTarget)
    HUD->>Main: SetTargetMonsterInfo(ResolvedTarget)
    Main->>Info: SetTargetMonster(ResolvedTarget)
    Info->>Info: 기존 델리게이트 RemoveDynamic
    Info->>Stat: OnHealthChanged / OnEnergyShieldChanged AddDynamic
    Stat-->>Info: 실시간 HP / ES 갱신
```

## 4. 트러블슈팅 기록

| **이슈** | **원인** | **해결** |
| --- | --- | --- |
| 몬스터 클릭 시 데미지가 2회 적용 | `AMEOPlayerCharacter::HandleSkillExecuted()` 내부에서 `Super::HandleSkillExecuted()`(즉시 타격 폴백)가 호출되면서 발사체 충돌과 중복 타격 발생 | 투사체 스킬 경로에서 `Super::HandleSkillExecuted()` 제거 (추후 스킬 전달 방식 `Projectile / Hitscan / AoE` 분기 예정) |
| 노멀 몬스터 타격 후 체력바 미유지 | 독립 카메라 구조로 `InstigatorPawn->GetController()`가 `nullptr` 반환 → `NotifyMonsterHit()` 미호출 | `GetWorld()->GetFirstPlayerController()` 폴백 추가로 해결 |
| `UnbindCurrentMonster()` 델리게이트 중복 | 해제 코드 작성 시 `RemoveDynamic` 대신 `AddDynamic` 오타 및 `OnEnergyShieldChanged` 누락 | `RemoveDynamic`으로 교정 및 ES 델리게이트 해제 추가 |
| `ResolveTargetMonsterForHUD()` 호버 미동작 | `if (HoveredMonster->IsCharacterDead())` 조건에서 `!` 누락 | `if (!HoveredMonster->IsCharacterDead())`로 수정 |

## 5. 추후 리팩토링 / 기술 부채 (Tech Debt)

- [ ]  **부모→자식 역방향 의존 제거:** 현재 `MEOCharacterBase.cpp`가 `MEOMonsterBase.h`를 include하고 `IsA<AMEOMonsterBase>()`로 판별 중 → 추후 `AMEOMonsterBase::ReceiveDamagePacket()` 오버라이드로 분리
- [ ]  **멀티플레이 원격 클라이언트 동기화 (13~14주차):** 현재 `NotifyMonsterHitToController()`는 `IsLocalController()` 조건으로 Listen Server/싱글 전용 → `AMEOPlayerController`에 `Client_NotifyMonsterHit(AActor*)` RPC 추가 예정
- [ ]  **스킬 전달 방식 분기 (6~9주차):** `DT_ActiveSkills`의 스킬 유형(`Projectile`, `Hitscan`, `Grenade/AoE`, `Aura`)에 따라 `HandleSkillExecuted()` 분기 정리
- [ ]  **PoE2식 스킬바 클릭 할당 팝업 (6~9주차):** 무기 고유 스킬(`총 발사`, `기본탄`, `재장전`) 및 전투 스킬 6종 추가 시 `HotbarToSkillSlotMap` 기반 선택 팝업 구현