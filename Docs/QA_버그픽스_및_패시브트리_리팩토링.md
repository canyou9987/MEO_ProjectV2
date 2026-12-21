# QA 버그 픽스 및 패시브 트리 분기 리팩토링

## 1. 작업 개요
* **브랜치:** `refactor/PassiveTree-Cleanup`
* **목표:** Sprint 1~2 백로그 QA 이슈 3건 해결, 자원 자연 회복(리젠) 추가, 패시브 트리 무기 세트(Dual Spec) 분기·중복·환불 규칙 정상화

## 2. QA 버그 픽스 및 기능 보완
### 2.1 마나 소모 차감 및 자연 회복(리젠) (`Component/MEOStatComponent.h/.cpp`)
* **소모 차감 수정:** `RestoreResources()` 조건을 `> 0.0f`에서 `!FMath::IsNearlyZero(...)`로 변경하고 `FMath::Clamp`를 적용해 음수(자원 소모량)가 정상 차감되도록 수정
* **Zero-Tick 리젠 타이머 추가:** `BeginPlay()`에서 `0.1f` 간격의 `FTimerHandle(RegenTimerHandle)`을 등록하고 `HandleResourceRegenTick()`에서 마나/생명력 자연 회복 처리 (`EndPlay()`에서 `ClearTimer` 정리)
  * `BaseManaRegenPercentPerSec = 0.0175f` (초당 최대 마나의 1.75%, `Stat.ManaRegen.Flat` / `Stat.ManaRegen.Increased` 연동)
  * `BaseLifeRegenPerSec = 0.05f` (`Stat.LifeRegen.Flat` 연동)
* **안정성 정리 메모:** `EndPlay()` 말미 `Super::EndPlay(EndPlayReason);` 호출 및 `BeginPlay()` 타이머 등록의 `HasAuthority()` 블록 내부 이동 권장

### 2.2 동일 액티브 스킬 중복 장착 차단 & 공유 쿨타임 (`Component/MEOSkillComponent.cpp`, `UI/MEOSkillBarWidget.cpp`)
* **중복 장착 차단:** `SocketActiveSkill()`에서 다른 슬롯(`Existing.SkillSlotIndex != SkillSlotIndex`)에 동일한 `ActiveSkillRowName`이 이미 장착된 경우 등록 거부
* **공유 쿨타임 전환:** `TryActivateSkill()`의 쿨타임 키를 슬롯 조합 키에서 `ActiveSkillRowName`으로 통일하고, `UMEOSkillBarWidget::RefreshCooldownStates()`도 `SlotWidget->GetCurrentSkillRowName()`으로 조회하도록 변경

### 2.3 액티브 젬 해제 시 연결 보조 젬 일괄 반환 (`GameMode/MEOPlayerController.cpp`)
* `Server_RequestUnsocketGemToInventory_Implementation()` 내부에 `DT_ItemBase` 역탐색 헬퍼(`FindItemBaseRowForGem`) 추가
* `SupportSocketIndex == -1`(액티브 해제)일 때 `Entry.LinkedSupportGemRowNames`를 순회하며 연결된 보조 젬도 인벤토리로 반환한 뒤 `UnsocketActiveSkill()` 호출

## 3. 패시브 트리 무기 세트 분기 버그 수정 및 클린업
### 3.1 `UMEOPassiveTreeComponent` (`Component/MEOPassiveTreeComponent.cpp`)
* **공용→무기세트 경계 차단:** `GatherNodeSetForBranch()`에서 `WeaponSetIndex == 0`(공용)일 때 `WeaponSet1PassiveNodes` / `WeaponSet2PassiveNodes`를 합치던 조건을 제거하여, 공용 노드는 공용 노드(및 시작 노드)에만 연결되도록 수정
* **세트 간 중복 투자 차단:** `CanAllocateNode()`에서 `CommonPassiveNodes`, `WeaponSet1PassiveNodes`, `WeaponSet2PassiveNodes` 전체를 대상으로 중복 여부를 검사하여 세트 1·2에 동일 노드를 동시에 찍을 수 없도록 수정

### 3.2 `UMEOPassiveTreeWidget` (`UI/MEOPassiveTreeWidget.cpp`)
* **모드 외 환불 차단:** `HandleNodeRightClicked()`에서 실제 투자된 브랜치로 `TargetSet`을 자동 우회하던 로직을 삭제하고, 현재 선택된 모드(`CurrentAllocateMode`)로만 환불 요청하도록 수정

## 4. 검증 결과 (PIE)



https://github.com/user-attachments/assets/5437b15e-44e9-4339-a8ab-8002f256d2f7




https://github.com/user-attachments/assets/c763b45c-3e50-4482-9a3e-44a87dfb8705


* **마나 차감 및 리젠:** 스킬 시전 시 마나 차감(`45/50`) 후 `0.1초` 간격으로 `50/50`까지 자연 회복 확인
* **생명력 리젠 및 환불 클램프:** 패시브 투자 후 `100/135 → 101/135` 회복 확인, 노드 반납 시 `100/100`으로 정상 클램프 확인
* **중복 스킬 차단:** `Skill_Fireball` 장착 상태에서 다른 슬롯에 동일 스킬 중복 장착 차단 확인
* **액티브·보조 젬 반환:** 액티브 해제 시 스킬 젬과 연결된 보조 젬이 모두 인벤토리로 반환되는 것 확인
* **패시브 트리 분기 규칙:** 세트 1/2 중복 투자 불가, 세트 2 노드 뒤 공용 노드 잠김 유지, 세트 1 모드에서 세트 2 노드 환불 차단 모두 확인
