# WBP_MainHUD 하단 스킬 바 연동 (2026-12-20)

- **작성일:** 2026-12-20
- **브랜치:** `feature/Skill-UI-Connect`
- **문서 용도:** 노션 내부 기록용
- **상태:** 완료 (후속 이슈 3건 기록)

---

## 1. 작업 목표 및 설계 방향

- **목표:** PoE2 스타일의 2단 하단 스킬 바(윗줄 마우스 3칸 + 아랫줄 키보드 6칸)를 `WBP_MainHUD` 우측 마나 구체 옆에 연동
- **작업 방식:** C++에서 위젯 기능 및 데이터 바인딩 구성, WBP 디자이너에서 UI 레이아웃 직접 조립 (`BindWidgetOptional` 활용)
- **구조 분리:** 기존 `InventoryWidget`/`InventorySlotWidget`, `PassiveTreeWidget`/`PassiveNodeWidget` 패턴과 동일하게 분리
    - `UMEOSkillSlotWidget` (`WBP_SkillSlot`): 단일 슬롯 UI 표현 담당
    - `UMEOSkillBarWidget` (`WBP_SkillBar`): 9개 슬롯 컨테이너 및 델리게이트/쿨타임/마나 상태 동기화
    - `UMEOMainHUDWidget` (`WBP_MainHUD`): `BindToCharacter()`에서 `SkillBarWidget` 연결

---

## 2. 구현 및 수정 내역

![Unreal Engine 5 Screenshot 2026.12.20 - 19.26.15.11.png](Unreal_Engine_5_Screenshot_2026.12.20_-_19.26.15.11.png)

### ① `UMEOSkillSlotWidget` (`MEOSkillSlotWidget.h/.cpp`)

- `SetEmptyState()`, `SetSkillState()`, `SetCooldownState()`, `SetInsufficientMana()` 구현
- `BindWidgetOptional` 슬롯 구성:
    - `SkillIconImage`, `SkillNameText`, `SkillLevelText`, `KeyBindText`, `ManaCostText`
    - `AuraActiveBorder` (정신력 오라 활성 표시)
    - `CooldownOverlay`, `CooldownText` (쿨타임 게이지 및 남은 시간)
    - `InsufficientManaOverlay` (마나 부족 어둡게 덮기)

### ② `UMEOSkillBarWidget` (`MEOSkillBarWidget.h/.cpp`)

- `SkillSlot_0~2` (LMB, MMB, RMB) / `SkillSlot_3~8` (Q, E, R, F, C, V) 9개 슬롯 매핑
- `UMEOSkillComponent` (`OnSkillSlotUpdated`, `OnSpiritAuraToggled`, `OnSkillExecuted`) 및 `UMEOStatComponent` (`OnManaChanged`) 델리게이트 구독
- `NativeTick()`에서 `UMEOTimeSubsystem::GetRemainingCooldown()`을 조회해 쿨타임 갱신

### ③ `UMEOMainHUDWidget` & WBP 조립

- `WBP_SkillSlot` (64×64, `SizeBox` + `Overlay` 계층 구성) 제작
- `WBP_SkillBar` (윗줄 3칸 / 아랫줄 6칸 `VerticalBox` + `HorizontalBox`) 제작
- `WBP_MainHUD` 하단 우측 마나 구체 옆에 `SkillBarWidget` 배치 및 바인딩 연결

---

## 3. 트러블슈팅 기록

1. **`FMEOResourceCost::ManaCost` 컴파일 에러**
    - **원인:** `FMEOResourceCost` 구조체에 `ManaCost` 필드가 없고 `ResourceType`, `BaseCost`, `SupportCostMultiplier`, `CostReductionPercent`로 분리되어 있음
    - **해결:** `BaseCost * SupportCostMultiplier * (1 - CostReductionPercent)`로 최종 소모량을 계산하고 `EMEOResource::Mana`일 때만 마나 부족 체크용으로 캐싱하도록 수정
2. **쿨타임 게이지 미갱신 (`CachedBaseCooldowns` 누락)**
    - **원인:** `RefreshSingleSlot()` 수정 과정에서 `BaseCooldown` 캐싱 코드가 빠져 비율 계산이 정상 동작하지 않음
    - **해결:** `ActiveSkillDataTable`에서 `BaseCooldown`을 읽어 `CachedBaseCooldowns[SlotIndex]`에 저장하도록 복구
3. **쿨타임이 0으로만 조회되던 문제**
    - **원인:** `MEOSkillComponent`는 `Slot_%d_%s` 형식으로 쿨타임 키를 등록하는데, `MEOSkillBarWidget`은 `ActiveSkillRowName`만으로 조회하여 키 불일치 발생
    - **해결:** `RefreshCooldownStates()`의 조회 키를 `FString::Printf(TEXT("Slot_%d_%s"), i, *SlotWidget->GetCurrentSkillRowName().ToString())`로 통일

---

## 4. PIE 검증 결과

- [x]  `[0] Skill_Fireball` 장착 시 하단 스킬 바 반영 확인
- [x]  시전 직후 `CooldownOverlay` 및 남은 시간(`7.2`초 등) 정상 감소 확인

---

## 5. 확인된 후속 이슈 / 폴리싱 메모

- **동일 스킬 쿨타임 정책:** 현재 `Slot_%d_%s` 키 구조라 슬롯별 독립 쿨타임으로 동작함 (0번과 4번에 같은 `Skill_Fireball`을 둬도 0번만 쿨이 돔). 추후 스킬명 공유 쿨타임으로 바꿀지 정책 결정 필요
- **마나 코스트 차감 및 리젠 점검 필요:** PIE 테스트에서 시전 시 마나 소모 반영과 자연 회복(리젠)이 기대대로 동작하지 않는 것으로 보임 → 추후 `MEOStatComponent::RestoreResources()`(음수 차감 처리 여부) 및 마나 리젠 틱/타이머 로직 점검 예정
- **액티브 해제 시 보조 젬 인벤토리 미반환:** `Skill_Fireball` 장착 후 보조 젬(`Support_AddedFire`)을 연결한 상태에서 `액티브 해제` 버튼 클릭 시, 액티브 스킬 젬(`Skill_Fireball`)은 인벤토리로 정상 반환되지만 연결되어 있던 보조 젬은 스킬창에서만 사라지고 인벤토리로 돌아오지 않음 → `RequestUnsocketGemToInventory` / `UnsocketActiveSkill` 처리 시 연결된 `LinkedSupportGemRowNames` 순회 반환 로직 추가 필요
- **스킬 아이콘 이미지:** 폴리싱 단계에서 `FMEOActiveSkillTableRow`에 `TSoftObjectPtr<UTexture2D>` 추가 후 `SkillIconImage`에 연결
- **스킬 바 키 자유 배치:** 현재 스킬 메뉴 슬롯 순서 = 스킬 바 순서. 필요 시 추후 슬롯 클릭 배정 팝업 확장

---

## 6. 다음 단계

- **Sprint 2:** 캐릭터 스탯 창 UI 연동 (`feature/CharacterSheet-UI` — `UMEOCharacterSheetWidget` / `WBP_CharacterSheet`)
- **Sprint 3:** 패시브 트리 리팩토링 (`refactor/PassiveTree-Cleanup`)