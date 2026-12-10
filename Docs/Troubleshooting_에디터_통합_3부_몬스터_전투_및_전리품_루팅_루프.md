# 에디터 통합 및 트러블슈팅 기록 (3부): 몬스터 전투·사망 및 전리품 드랍·루팅 코어 루프

## 1. 진행 요약 (5단계 완료)

* **몬스터 블루프린트 구성 (`BP_MEOMonsterBase`):** `AMEOMonsterBase` 상속, 적대 진영(`Faction = Enemy`), 레벨/등급 스케일링 및 캡슐 콜리전(`ECC_Pawn`) 검증
* **전리품 액터 구성 (`BP_MEOLootItemActor`):** `AMEOLootItemActor` 상속, 월드 시각화용 스태틱 메시(`ItemMesh`) 및 커서 레이캐스트(`ECC_Visibility`) 콜리전 설정
* **아이템·접사·드랍 데이터 테이블 3종 구축:** `DT_ItemBase` (`FMEOItemBaseRow`), `DT_Affixes` (`FMEOAffixTableRow`), `DT_LootDrop` (`FMEOLootTableEntry`) 생성 및 `BP_MEOGameMode` / `BP_MEOMonsterBase` 연결
* **핵심 게임플레이 루프 검증 완료:**
  `좌클릭 투사체 발사` $\rightarrow$ `서버 피격 판정` $\rightarrow$ `UMEODamageSubsystem 6단계 데미지 연산` $\rightarrow$ `몬스터 사망(HandleDeath)` $\rightarrow$ `BP_MEOLootItemActor 바닥 스폰` $\rightarrow$ `마우스 호버 + F키(IA_Interact) 인벤토리 획득`

---

## 2. 데이터 아키텍처 설계 기록: `DT_ItemBase`와 `DT_LootDrop`의 분리

* **외래 키(Foreign Key) 기반 테이블 정규화:**
  * `DT_ItemBase`는 아이템의 고유 물리·장착 규격(인벤토리 그리드 크기, 장착 가능 슬롯, 최대 중첩 수, 화폐 여부)만을 정의하는 **마스터 도감**으로 분리.
  * `DT_LootDrop`은 몬스터·보스·상자 등 출처별 드랍 후보와 가중치(`DropWeight`), 수량 범위(`MinStack`~`MaxStack`)를 정의하며, `ItemBaseRowName`으로 `DT_ItemBase` 행을 참조.
  * 이를 통해 일반 몬스터, 보스, 상자마다 별도의 드랍 풀을 독립적으로 운용하면서도 베이스 아이템 스펙 변경 시 단일 테이블만 수정할 수 있도록 구조화.
* **무상태(Stateless) 드랍 연산 서브시스템 (`UMEODropSubsystem`):**
  * 서브시스템 내부에 특정 데이터 테이블 상태를 캐싱하지 않고, 호출 측(`AMEOMonsterBase`, `AMEOGameMode`)으로부터 `TArray<FMEOLootTableEntry>`와 `UDataTable*`를 전달받아 IIQ/IIR 기반 수량·희귀도·접사 롤링만 수행하도록 결합도 최소화.

---

## 3. 핵심 트러블슈팅 (Troubleshooting)

### Issue 1. 몬스터 사망 후 전리품 액터가 스폰되지 않는 현상

* **증상 (Symptom):**
  * 투사체 3회 적중 후 몬스터 체력이 0이 되어 `HandleDeath()` 및 액터 소멸은 정상 실행되나, 사망 위치에 전리품 액터가 스폰되지 않고 `World Outliner`에도 생성되지 않음.
* **원인 분석 (Root Cause):**
  * `AMEOMonsterBase::HandleDeath()` 내부에서 `if (LootDropTable)`이 유효할 때만 `UMEODropSubsystem::GenrateLootDrops()` 및 `OnMonsterLootDropped` 브로드캐스트를 수행하도록 설계되어 있으나, `BP_MEOMonsterBase`의 `LootDropTable` 슬롯이 비어 있었음.
  * 또한 `BP_MEOGameMode`의 `LootItemActorClass`가 시각화 메시가 없는 기본 C++ 클래스(`AMEOLootItemActor`)로 남아 있었음.
* **해결 방안 (Resolution):**
  * `FMEOLootTableEntry` 구조체 기반 `DT_LootDrop`을 생성하여 `Item_IronSword` 드랍 행(`DropWeight = 100.0`)을 등록하고 `BP_MEOMonsterBase`의 `LootDropTable`에 할당.
  * `BP_MEOGameMode`의 `Class Defaults`에서 `LootItemActorClass`를 시각화 메시가 포함된 `BP_MEOLootItemActor`로 교체.

---

### Issue 2. 전리품 액터의 커서 호버 및 `F`키 루팅 콜리전 설정

* **증상 (Symptom):**
  * 스폰된 전리품 액터 위에 마우스 커서를 올리고 `F`(`IA_Interact`)를 누를 때 커서 레이캐스트가 대상을 인식할 수 있어야 함.
* **원인 분석 (Root Cause):**
  * `AMEOPlayerController::GetActorUnderCursor()`가 `ECC_Visibility` 트레이스 채널을 사용하므로, 드랍 액터의 스태틱 메시 컴포넌트가 `Visibility` 채널을 `Block`하지 않으면 커서 히트 판정에서 누락됨.
* **해결 방안 (Resolution):**
  * `BP_MEOLootItemActor`의 `ItemMesh` 컴포넌트에 테스트용 스태틱 메시를 할당하고 `Collision Responses`에서 `Visibility` 채널이 `Block`으로 동작하도록 검증.

---

### Issue 3. 초기 프로토타이핑 단계의 `GameplayTags` 등록 타이밍 조율

* **상황 및 판단:**
  * 프로젝트 설정의 `GameplayTags`가 비어 있는 상태에서 5단계를 진행했으나, 코드 전반에서 `FGameplayTag::RequestGameplayTag(..., false)`를 사용해 미등록 태그로 인한 런타임 경고나 크래시 없이 기본 전투·드랍 루프가 정상 동작함을 확인.
  * 현재 단계에서는 최소 검증 태그(`Damage.Fire`, `Skill.Projectile`)만 우선 등록하고, 원소·상태이상·접사 전체 태그 계층화(`Damage.*`, `Ailment.*`, `Stat.*`)는 데이터 테이블 세밀화 단계에서 일괄 설계하기로 결정.

---

## 4. 향후 통합 로드맵 (6단계)

* **6단계 A (HUD & UMG 인벤토리 UI 연동):** `AMEOHUD`에 체력/마나 구체, 퀵슬롯 바, `I`키 그리드 인벤토리 위젯을 바인딩하여 루팅한 `Item_IronSword`(`1x3`)의 시각적 확인 및 장비 착용 검증
* **6단계 B (몬스터 AI 추격·반격 루프 연동):** `BP_MEOMonsterBase`에 `AIController`와 `Behavior Tree`를 연결하여 플레이어 감지(`AggroRadius`), 추격, 근접/원거리 공격 시전 검증