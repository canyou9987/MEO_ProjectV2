# 맵 루프 전리품 스냅샷 & 사망 복귀 UI 연동 개발 로그

- **작성일:** 2026-12-27
- **엔진/언어:** Unreal Engine 5.5.4 / C++ & UMG
- **완료 범위:**
    - `[Map/Loot]` 전투맵 바닥 전리품(`GroundLootItems`) 스냅샷 저장·복원
    - `[UI/Death]` 사망 시 포탈 차감 및 은신처 복귀 UI(`WBP_DeathScreen`) 연동
    - `[Map/Loop]` 은신처(`L_Hideout`) ↔ 전투맵(`L_CombatMap`) 포탈 루프 및 맵 실패/초기화 검증

## 1. 전체 시스템 흐름 (Mermaid)

### 1-1. 맵 이동 및 전리품 스냅샷 유지 흐름

```mermaid
flowchart TD
    A[L_Hideout: 맵 디바이스 경로석 사용] --> B[MEOMapManagerSubsystem 세션 초기화]
    B --> C[원형 6포탈 스폰]
    C --> D[포탈 진입 -> L_CombatMap]
    D --> E{전투 진행 / 아이템 드랍}
    E -->|몬스터 처치| F[HandleDeath에서 처치 목표 차감 SSOT]
    E -->|전리품 스폰| G[HandleMonsterLootDropped는 스폰만 담당]
    E -->|포탈로 은신처 복귀| H[SavePlayerProgressBeforeTravel]
    H --> I{bIsTargetCombatLevel == true?}
    I -->|Yes| J[몬스터·바닥 전리품 스냅샷 저장]
    I -->|No| K[스냅샷 덮어쓰기 방지]
    J --> L[L_Hideout 복귀: 전리품 미표시]
    L -->|재진입| D
```

### 1-2. 사망 → 포탈 차감 → 은신처 복귀 시퀀스

```mermaid
sequenceDiagram
    participant PC as AMEOPlayerCharacter
    participant GM as AMEOGameMode
    participant MS as UMEOMapManagerSubsystem
    participant Ctrl as AMEOPlayerController
    participant HUD as AMEOHUD
    participant UI as WBP_DeathScreen

    PC->>PC: HandleDeath() / BackupStateToPlayerState()
    Note over PC: 독립 카메라 구조로 GetOwner()에서 Controller 확보
    PC->>GM: HandlePlayerDeath(OwnerController)
    GM->>MS: ConsumePortal() (활성 세션 포탈 1회 차감)
    MS-->>GM: RemainingPortals, bMapFailed 반환
    GM->>Ctrl: Client_ShowDeathScreen(RemainingPortals, bMapFailed)
    Ctrl->>HUD: ShowDeathScreen(RemainingPortals, bMapFailed)
    HUD->>UI: BP_OnDeathScreenShown -> 남은 포탈/맵 실패 텍스트 갱신
    UI-->>Ctrl: [은신처로 복귀] 클릭 -> RequestReturToHideOutAfterDeath()
    Ctrl->>GM: Server RPC -> SavePlayerProgressBeforeTravel()
    GM->>Ctrl: OpenLevel("L_Hideout")
```

## 2. 주요 코드 변경사항

| **파일** | **변경 내용** | **역할** |
| --- | --- | --- |
| **`MEOGameMode.cpp`** | `HandleMonsterLootDropped()` 내 처치/목표 차감 블록 제거 | 몬스터 사망 보고를 `MEOMonsterBase::HandleDeath()` 단일 지점(SSOT)으로 일원화 |
| **`MEOGameMode.cpp`** | `SavePlayerProgressBeforeTravel()` 조건에 `bIsTargetCombatLevel &&` 추가 | 은신처에서 전투맵으로 나갈 때 빈 바닥 목록으로 스냅샷이 덮어써지는 현상 방지 |
| **`MEOGameMode.cpp`** | `HandlePlayerDeath()`에서 `ConsumePortal()` 후 `Client_ShowDeathScreen()` 호출 | 서버 권한으로 포탈 차감 및 맵 실패 여부를 확정한 뒤 클라이언트에 UI 표시 지시 |
| **`MEOPlayerCharacter.cpp`** | `HandleDeath()`에서 `Owner`로 컨트롤러를 조회해 `MEOGameMode::HandlePlayerDeath()` 호출 | 독립 카메라(`AMEOCameraPawn`) 구조에서도 사망 파이프라인이 정상 진입되도록 연결 |
| **`MEOPlayerController.h/.cpp`** | `Client_ShowDeathScreen`, `RequestReturToHideOutAfterDeath`, `Server_RequestReturnToHideoutAfterDeath` 추가 | 사망 UI 표시 RPC 및 버튼 클릭 시 스냅샷 저장 후 `L_Hideout` 이동 |
| **`MEOHUD.h/.cpp`** | `ShowDeathScreen()`, `DeathScreenWidgetClass`, `BP_OnDeathScreenShown` 추가 | 사망 모달 위젯 생성(`AddToViewport(100)`) 및 남은 포탈 수/실패 상태 BP 전달 |
| **`WBP_DeathScreen` / `BP_MEOHUD`** | 딤 배경 + 중앙 모달(`Text_Title`, `Text_PortalInfo`, `Btn_ReturnToHideout`) 구성 및 이벤트 바인딩 | 남은 포탈 수 동적 출력 및 은신처 복귀 버튼 연동 |

## 3. 트러블슈팅 (Troubleshooting)

### ① 희귀/보스 처치 목표가 2번 차감되는 문제

- **원인:** 사망 처리를 `MEOMonsterBase::HandleDeath()`로 일원화하는 과정에서 `AMEOGameMode::HandleMonsterLootDropped()` 내부의 기존 `MarkMonsterDead()`, `NotifyRareMonsterKilled()`, `NotifyMapBossDefeated()` 호출 블록이 남아 있었음.
- **해결:** `HandleMonsterLootDropped()`의 목표 차감 블록을 완전히 제거하고, 바닥 아이템 스폰(`SpawnActor`)만 담당하도록 역할을 분리.

### ② 은신처 복귀 후 전투맵 재진입 시 바닥 전리품이 사라지는 문제

- **원인:** `SavePlayerProgressBeforeTravel()` 내부 조건문에 `bIsTargetCombatLevel` 체크가 빠져 있어, `L_Hideout`에서 다시 `L_CombatMap`으로 넘어갈 때 빈 바닥 아이템 목록으로 기존 스냅샷을 덮어씀.
- **해결:** 저장 조건을 `if (bIsTargetCombatLevel && (Inprogress || BossEncounter || Completed))`로 수정해 전투맵에서 벗어날 때만 스냅샷을 갱신하도록 수정.

### ③ 플레이어 체력이 `0`이 되어도 사망 UI가 뜨지 않는 문제 (`[MapDeath]` 로그 미출력)

- **원인:**
    1. `AMEOPlayerCharacter::HandleDeath()`에서 `MEOGameMode::HandlePlayerDeath()` 호출이 누락되어 있었음.
    2. 프로젝트가 **독립 카메라 구조**(`PlayerController`가 `AMEOCameraPawn`을 `Possess`하고 전투 캐릭터는 `Owner`로만 연결)라서, `GetController()`만 호출하면 `nullptr`가 반환됨.
- **해결:**

```cpp
if (HasAuthority())
{
    if (UWorld* World = GetWorld())
    {
        if (AMEOGameMode* MEOGM = World->GetAuthGameMode<AMEOGameMode>())
        {
            AController* OwnerController = GetController();
            if (!OwnerController)
            {
                OwnerController = Cast<AController>(GetOwner());
            }

            if (OwnerController)
            {
                MEOGM->HandlePlayerDeath(OwnerController);
            }
        }
    }
}
```

## 4. PIE 검증 결과

- ✅ **`L_CombatMap` ↔ `L_Hideout` 왕복:** 보스 처치 후 드랍된 전리품이 전투맵 재진입 시 동일 위치에 유지되며, 은신처에는 넘어오지 않음.
- ✅ **사망 시 포탈 차감 & UI 표시:** `You Died` 모달이 정상 출력되고 `남은 포탈: 4개` → `3개` → `1개` → `모든 포탈을 소모했습니다 (맵 실패)`까지 순차 반영.
- ✅ **신규 경로석 초기화:** 이전 맵에서 보스 체력을 깎은 상태로 맵을 마친 뒤 새 경로석을 열어 진입하면 이전 스냅샷 없이 새 맵 상태로 초기화됨.

## 5. TODO / 개선 예정

- [ ]  **레벨 이동 시 스킬 쿨타임 유지:** `OpenLevel()` 시 월드 시간이 리셋되어 쿨타임이 풀리는 현상 개선 (`SkillComponent` 남은 쿨타임 `TMap<int32, float>`을 `UMEOGameInstance`에 백업/복원).
- [ ]  **함수명 오타 정리:** `RequestReturToHideOutAfterDeath` → `RequestReturnToHideoutAfterDeath` (리팩토링 시 `WBP_DeathScreen` 연결 함께 갱신).
- [ ]  **위젯 지정자 정리:** `MEOHUD.h`의 `DeathScreenWidgetInstance`에서 `EditDefaultsOnly` 제거.
- [ ]  **다음 작업:** `[Refactor] IMEOInteractableInterface 도입` (상호작용 우선순위 분기 정리).