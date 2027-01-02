# Project Waystone: Overdrive (MEO_ProjectV2)

Unreal Engine 5 C++ 기반 쿼터뷰 액션 RPG 프레임워크 포트폴리오입니다.

---

## 1. 시스템 아키텍처 및 기술 명세 (Docs)

구현 완료된 계층별 설계 의도와 데이터 파이프라인 문서입니다.

* **[Layer 1: 프레임워크 & 세션 계층 명세](./Docs/Layer_1_(프레임워크_&_세션_계층).md)**
  * `GameInstance` - `GameMode` - `PlayerState` 간 세이브 데이터 로드 및 단일 원본(SSOT) 파이프라인
  * `TMap` 네트워크 복제 우회(`TArray` 직렬화 후 `OnRep` 재구축) 및 20Hz RPC 스로틀링
  * 캐릭터 사망 시 시점·UI 유지를 위한 `CameraPawn` 및 `HUD` 생명주기 분리
* **[Layer 2 (1부): 전투 데이터 구조 및 핵심 연산 서브시스템 명세](./Docs/Layer_2_(1부)_전투_데이터_구조_및%20_핵심_연산_서브시스템_명세_2026.11.21.md)**
  * `UMEODamageSubsystem`: 6단계 데미지 연산 파이프라인(단방향 속성 전환, 합/곱연산 증폭, 방어도·저항 감쇄, ES/생명력 배분)
  * `UMEOResourceSubsystem`: 스킬 마나·생명력 소모 검증 및 오라·소환수 정신력(Spirit) 영구 점유 관리
  * `FMEODamagePacket` 기반 5대 속성별 실피해 보존을 통한 후속 상태이상 계층 결합도 분리
* **[Layer 2 (2부-A): 주사위 및 엔트로피 난수 엔진 명세](./Docs/Layer_2_(2부-A)_주사위_및_엔트로피_난수_엔진_명세_20261122.md)**
  * `UMEODiceSubsystem`: 언리얼 표준 `FRandomStream` 기반 `NdX + C` 주사위, 행운/불운(Advantage) 판정 및 가중치 추첨
  * 엔트로피(PRNG) 누적·이월 알고리즘을 통한 방어 판정 불운 방지 및 공격·드랍 순수 난수(True RNG) 분리 설계
* **[Layer 2 (2부-B): 상태이상 판정 및 DoT/CC 틱 제어 명세](./Docs/Layer_2_(2부-B)_상태이상_판정_및_DoT_CC_틱_제어_명세.md)**
  * `UMEOAilmentSubsystem`: `UTickableWorldSubsystem` 기반 중앙 집중식 0.25초 주기 DoT 정산 및 타이머 제어
  * 6대 상태이상(점화·중독·출혈·감전·동결·기절) 판정 규칙 및 중첩/최고 위력 우선 갱신 파이프라인
* **[Layer 2 (3부-A): 시간, 쿨타임 및 행동 속도 제어 명세](./Docs/Layer_2_(3부-A)_시간_쿨타임_및_행동_속도_제어_명세.md)**
  * `UMEOTimeSubsystem`: 유휴 상태 자동 틱 정지(`ActiveCooldownsMap.Num() > 0`) 기반 스킬/내부 쿨타임 일괄 차감
  * 동결(`Freeze`) 상태이상 시 행동 속도 `0%` 최우선 고정 및 가감속 모디파이어 곱연산 누적 파이프라인
* **[Layer 2 (3부-B): 이벤트 트리거 및 메타 젬 파이프라인 명세](./Docs/Layer_2_(3부-B)_이벤트_트리거_및_메타_젬_파이프라인_명세.md)**
  * `UMEOTriggerSubsystem`: 치명타·처치·누적 피격·상태이상 조건부 자동 스킬 시전 파이프라인
  * 동기 재귀 호출 깊이 제한(`MAX_TRIGGER_RECURSION_DEPTH`) 및 내부 쿨타임(`InternalCooldown`) 이중 무한 루프 방지
* **[Layer 2 (4부-A): 루트 드랍 및 접사 추첨 엔진 명세](./Docs/Layer_2_(4부-A)_루트_드랍_및_접사_추첨_엔진_명세.md)**
  * `UMEODropSubsystem`: IIQ/IIR 스탯 반영 드랍 횟수·희귀도 가중치 산출 및 서버 권한 `FGuid` 발급
  * 아이템 레벨(`iLvl`), 중복 스탯 그룹(`StatTag`) 및 부위·무기군 태그(`AllowedItemTags`/`ForbiddenItemTags`) 필터링 기반 접사 롤링 파이프라인
* **[Layer 2 (4부-B): 화폐 크래프팅 및 아이템 변이 엔진 명세](./Docs/Layer_2_(4부-B)_화폐_크래프팅_및_아이템_변이_엔진_명세.md)**
  * `UMEOEconomySubsystem`: 7대 화폐 오브(진화·확장·변화·제왕·엑잘티드·카오스·바알) 기반 희귀도 승급, 장비 태그 기반 접사 변이 및 타락 잠금 파이프라인
* **[Layer 2 (5부-A): 경로석 인스턴스 및 맵 진행 제어 명세](./Docs/Layer_2_(5부-A)_경로석_인스턴스_및_맵_진행_제어_명세.md)**
  * `UMEOMapManagerSubsystem`: 경로석(Waystone) 티어·지역 레벨 매핑, 전역 모디파이어(IIQ/IIR/PackSize) 집계 및 포탈 수명 관리
  * 희귀 몬스터·보스 처치 진행도 추적 및 드랍 컨텍스트(`BuildLootContextForCurrentZone`) 자동 조립 브릿지
* **[Layer 2 (5부-B): 퀘스트 상태 및 목표 추적 엔진 명세](./Docs/Layer_2_(5부-B)_퀘스트_상태_및_목표_추적_엔진_명세.md)**
  * `UMEOQuestSubsystem`: 데이터 테이블 기반 퀘스트 선행 조건 검증, 다중 목표 진행도 추적 및 세이브 직렬화 파이프라인
  * `OnQuestRewardGranted` 델리게이트 분리를 통한 `GameMode`·`PlayerState` 보상 지급 결합도 최소화
* **[Layer 3 (1부): 캐릭터 전투 스탯 및 런타임 자원 관리 컴포넌트 명세](./Docs/Layer_3_(1부)_캐릭터_전투_스탯_및_런타임_자원_관리_컴포넌트_명세.md)**
  * `UMEOStatComponent`: Zero-Tick 이벤트 구동 스탯 집계 엔진 및 Dual Spec 1/2번 무기 세트 전환 필터링
  * `FMEOCombatStatSnapshot`·`FMEOResourcePool`·`FMEODamagePool` 조립을 통한 Layer 2 전투 파이프라인 직결
* **[Layer 3 (2부): 2D 격자 인벤토리 및 장비·크래프팅 컴포넌트 명세](./Docs/Layer_3_(2부)_2D_격자_인벤토리_및_장비·크래프팅_컴포넌트_명세.md)**
  * `UMEOInventoryComponent`: POE2 스타일 2D 격자(12×5) AABB 충돌 검사, 스택 병합 및 좌측 열 우선 자동 배치
  * Dual Spec(1/2번 무기 세트) 착용·교체·양손 무기 제약 규칙 및 `UMEOEconomySubsystem` 화폐 크래프팅 연동
* **[Layer 3 (3부): 패시브 스킬 트리 및 Dual Spec 분기 컴포넌트 명세](./Docs/Layer_3_(3부)_패시브_스킬_트리_및_Dual_Spec_분기_컴포넌트_명세.md)**
  * `UMEOPassiveTreeComponent`: 데이터 테이블 기반 무방향 그래프 패시브 트리 및 Dual Spec(공용 0번 / 무기 세트 1·2번) 독립 포인트 배분
  * 노드 환불 시 트리 중간 단절을 차단하는 BFS(너비 우선 탐색) 그래프 연결성 검증 및 `UMEOStatComponent` 스탯 재계산 동기화
* **[Layer 3 (4부): 액티브·보조 젬 소켓 및 스킬 시전 파이프라인 컴포넌트 명세](./Docs/Layer_3_(4부)_액티브_보조_젬_소켓_및_스킬_시전_파이프라인_컴포넌트_명세.md)**
  * `UMEOSkillComponent`: 액티브 스킬(0~8번 슬롯) 및 직렬 보조 젬(최대 5링크) 소켓 관리, 동적 유효 태그 합집합 호환성 검증
  * 쿨타임·자원·정신력(Spirit) 오라 토글 결제, 공격(`Attack`)/주문(`Spell`) 분기 데미지 패킷 조립 및 메타 트리거 동기화
* **[Layer 3 (5부): C++ UMG UI 아키텍처 및 데이터·이벤트 파이프라인 명세](./Docs/Layer_3_C++_UMG_UI_아키텍처,_데이터·이벤트_파이프라인,트러블슈팅.md)**
  * `UMEOMainHUDWidget`·`UMEOInventoryWidget`·`UMEOInventorySlotWidget` 3단 위젯 분리 및 `BindWidgetOptional` 계약 기반 WBP 조립
  * Zero-Tick 이벤트 구동(Push) 체력·마나·ES 게이지 동기화 및 12×5 2D 격자 인벤토리 다중 슬롯 점유 렌더링 파이프라인
* **[Layer 4 (1부): 공통 전투 캐릭터 베이스 명세](./Docs/Layer_4_(1부)_공통_전투_캐릭터_베이스_명세.md)**
  * `AMEOCharacterBase`: 플레이어·몬스터 공용 `Stat`/`Skill` 컴포넌트 내장 및 6단계 피격 정산 허브(`ReceiveDamagePacket`) 통합
  * 동결(`Freeze`) 상태이상 연동 이동 속도 제어 및 중복 사망 차단 파이프라인
* **[Layer 4 (2부): 플레이어 캐릭터 및 세션·입력 통합 파이프라인 명세](./Docs/Layer_4_(2부)_플레이어_캐릭터_및_세션·입력_통합_파이프라인_명세.md)**
  * `AMEOPlayerCharacter`: `Inventory`·`PassiveTree` 컴포넌트 조립 및 `AMEOPlayerState` 양방향 복원·실시간 백업 동기화
  * `AMEOPlayerController` 서버 RPC 연동 스킬 조준 시전, 무적 프레임(i-Frame) 구르기 회피 및 Dual Spec 무기 스왑 실행
* **[Layer 4 (3부): 전투 투사체 및 오브젝트 풀링 연동 명세](./Docs/Layer_4_(3부)_전투_투사체_및_오브젝트_풀링_연동_명세.md)**
  * `AMEOProjectileBase` & `UMEOPoolingSubsystem`: 풀 재사용 초기화(`ActivateProjectile`/`DeactiveAndReturnToPool`), 관통·유도·광역 폭발(`TriggerAoEExplosion`) 판정 및 `DT_ActiveSkills` 데이터 주도 스폰 연동
* **[Layer 4 (4부): 몬스터 캐릭터 및 전투·진행도 연동 명세](./Docs/Layer_4_(4부)_몬스터_캐릭터_및_전투·진행도_연동_명세.md)**
  * `AMEOMonsterBase`: 등급별 스탯 스케일링(`UMEOStatComponent` 연동), 진영 판정 기반 팀킬 차단, 원거리 투사체·근접 범위 공격 분기 및 맵 진행도·전리품 추첨 직결 구조
* **[Layer 4 (5부): 몬스터 AI 및 양방향 전투 파이프라인 명세](./Docs/Layer_4_(5부)_몬스터_AI_및_양방향_전투_파이프라인_명세.md)**
  * `AMEOMonsterAIController`·`UMEOBTService_UpdateTarget`·`UMEOBTTask_AttackTarget`: 서버 권한 블랙보드·비헤이비어 트리 기반 타겟 탐색, NavMesh 추격 및 사거리 내 공격 전환 파이프라인
  * `DT_MonsterActiveSkills` 기반 몬스터 기본 공격 시전, 근접 원호 피격 정산(`ExecuteMeleeArcHit`) 및 HUD 체력 게이지 실시간 피드백 루프
* **[Layer 5: 월드 전리품(Loot) 스폰 및 루팅 상호작용 파이프라인 명세](./Docs/Layer_5_월드_전리품_스폰_및_루팅_파이프라인_명세.md)**
  * `AMEOLootItemActor` & `AMEOGameMode`: 몬스터 드랍 이벤트 구독, 원형 산개 스폰, `OnRep_ItemInstance` 복제 및 블루프린트 시각화 훅 연동
  * `AMEOPlayerController` 서버 권한 루팅 RPC, 2D 픽업 사거리 검증 및 중복 획득(`bIsPickedUp`) 차단 파이프라인
* **[아이템 · 크래프팅 · 장비창 시스템 구현 명세 (1~4단계)](./Docs/아이템_크래프팅_장비창_시스템_구현_명세서.md)**
  * `DT_ItemBase` 무기·방어구 기초 스탯 및 고정 속성(`Implicit`) 확장과 로컬(Local) 우선 연산 → 글로벌(Global) 합산 파이프라인
  * `UMEOItemTooltipWidget` 기반 희귀도 테마·베이스 스탯·접사 티어 호버 툴팁 및 화폐 오브 크래프팅(`Shift+좌클릭` 연속 적용) UX 구현
  * 전 부위 17개 장비 슬롯(무기 세트 1·2, 방어구, 장신구, 플라스크, 호신부) 배치, 양손 무기 제약 및 PoE2 스타일 Dual Spec 무기 세트 전환 연출
* **[아이템 태그 및 전투 스탯 파이프라인 연동 명세](./Docs/아이템_태그_및_전투_스탯_파이프라인_연동.md)**
  * `FMEOItemBaseRow` `ItemTags` 및 `FMEOAffixTableRow` `AllowedItemTags`/`ForbiddenItemTags` 기반 드랍·크래프팅 부위/무기군별 접사 필터링 아키텍처
  * 원소 저항 태그(`Stat.Resistance.*`) 및 `%` 스탯 소수점 비율(`0.0~1.0`) 단위 단일화
  * `Attack` vs `Spell` 데미지 패킷 조립 분기 안전장치, 캐스터 무기 주문 스탯 합산 및 한글 툴팁 포맷터 연동
* **[SubSystem: 오브젝트 풀링 시스템](./Docs/SubSystem_ObjectPooling.md)** *(작성 예정)*
  * `UMEOPoolingSubsystem` 기반 런타임 액터 재사용 및 GC 스파이크 방지

---

## 2. 에디터 통합 및 트러블슈팅 기록 (Troubleshooting)

C++ 코어 시스템을 언리얼 에디터 환경에 통합하고 PIE(Play In Editor) 검증 과정에서 해결한 주요 이슈 기록입니다.

* **[에디터 통합 1부: Enhanced Input 전환과 독립 카메라 조작계 트러블슈팅](./Docs/Troubleshooting_에디터_통합_1부_조작계_및_이동.md)**
  * **독립 카메라 무브먼트 무반응 해결:** 컨트롤러가 `AMEOCameraPawn`을 소유(`Possess`)하는 구조에서 전투 캐릭터(`Controller == nullptr`)의 물리 이동이 생략되는 현상을 `bRunPhysicsWithNoController = true` 설정으로 해결
  * **Enhanced Input 초기화 시점 교정:** `IMC` 등록 시점을 생성자에서 `BeginPlay()`의 로컬 플레이어 서브시스템 초기화 이후로 이관하고, 데이터 에셋(`Negate`) 기반 줌 반전 처리
  * **쿼터뷰 트윈스틱 조작감 구현:** 마우스 커서 방향 상시 회전 보간(`RInterpTo`)과 카메라 기준 WASD 8방향 구르기 방향 분리
* **[에디터 통합 2부: 데이터 테이블 스킬 시전 및 투사체·풀링 파이프라인 트러블슈팅](./Docs/Troubleshooting_에디터_통합_2부_스킬_데이터_및_투사체_풀링.md)**
  * **`BeginPlay` 초기화 순서 교정:** 블루프린트 `Event BeginPlay`보다 앞서 마스터 데이터 테이블이 주입되도록 C++ `Super::BeginPlay()` 이전으로 바인딩 시점 조정
  * **유도 타겟 오염 차단 및 태그 분리:** 지면(`Floor`) 액터가 유도 타겟으로 전달되는 현상을 `AMEOCharacterBase` 캐스팅 필터로 차단하고, 유도 비행 조건을 `Skill.Homing` 태그 기반으로 분리
  * **지형 충돌(`OnComponentHit`) 풀 반납 연결:** `ECC_WorldStatic` `Block` 충돌 시 즉시 폭발 판정 및 `UMEOPoolingSubsystem` 반납이 이루어지도록 히트 콜백 보완
* **[에디터 통합 3부: 몬스터 전투·사망 및 전리품 드랍·루팅 코어 루프 트러블슈팅](./Docs/Troubleshooting_에디터_통합_3부_몬스터_전투_및_전리품_루팅_루프.md)**
  * **데이터 테이블 정규화 설계:** 마스터 아이템 도감(`DT_ItemBase`)과 출처별 드랍 확률표(`DT_LootDrop`)를 외래 키(`ItemBaseRowName`) 구조로 분리하여 몬스터·보스·상자별 독립적인 드랍 풀 운용 기반 마련
  * **전리품 스폰 파이프라인 연동:** `BP_MEOMonsterBase`의 `DT_LootDrop` 할당 및 `BP_MEOGameMode`의 `LootItemActorClass`(`BP_MEOLootItemActor`) 바인딩으로 몬스터 처치 시 전리품 산개 스폰 완성
  * **코어 게임플레이 루프 검증:** 원거리 투사체 피격 → 6단계 데미지 정산 → 사망 및 전리품 드랍 → 커서 호버 `F`키 인벤토리 획득까지의 서버-클라이언트 루프 동작 확인
* **[에디터 통합 4부: C++ UMG UI 바인딩 및 2D 격자 인벤토리 시각화 트러블슈팅](./Docs/Layer_3_C++_UMG_UI_아키텍처,_데이터·이벤트_파이프라인,트러블슈팅.md)**
  * **`AMEOHUD` 바인딩 및 토글 파이프라인 연결:** `AMEOPlayerController::GetMEOHUD()`의 `Cast<AMEOHUD>(GetHUD())` 반환 및 `RequestToggleUI()` 연동을 통해 스폰 시 체력·마나 초기 동기화와 `I`키 창 토글 복구
  * **60칸 동적 슬롯 생성 조건 교정:** `UMEOInventoryWidget::BuildGridSlotsIfNeeded()`의 반전된 조건문을 조기 반환(`return`) 구조로 수정하여 `12×5` 60칸 슬롯 정상 생성
  * **UMG 클리핑 및 2D 다중 격자 점유 시각화 해결:** `WBP_MainHUD`의 `Size To Content`·앵커 배치 및 `Slot Padding (1.0)`으로 격자 경계선을 확보하고, `AMEOPlayerCharacter::BeginPlay()`에서 `GameMode` 마스터 데이터 테이블을 주입해 `1×3` 아이템의 다중 칸 점유 렌더링 검증
* **[에디터 통합 5부: 몬스터 AI Behavior Tree 조립 및 양방향 전투 루프 트러블슈팅](./Docs/Layer_4_(5부)_몬스터_AI_및_양방향_전투_파이프라인_명세.md)**
  * **C++ SSOT 블랙보드 키 동기화:** `AMEOMonsterAIController::BBKey_*` 상수에 맞춰 `BB_Monster` 키(`TargetActor`, `TargetLocation`, `IsInAttackRange`)를 구성하고 `NavMeshBoundsVolume` 기반 플레이어 추격 구현
  * **몬스터 기본 공격 데이터 테이블 연동:** `DT_MonsterActiveSkills`에 `Monster_BasicAttack` 행을 등록하고 `BaseCooldown`을 설정하여 근접 원호 피격 → 플레이어 체력 감쇄 → 사망에 이르는 양방향 전투 루프 검증
* **[에디터 통합 6부: 아이템 드랍 접사 롤링 및 장비 착용·스탯 실시간 동기화 루프](./Docs/MEO_ItemCoreLoop_Milestone.md)**
  * **드랍 시 희귀도 및 접사 자동 롤링 연결:** `UMEODropSubsystem::GenerateLootDrops()`와 `AMEOMonsterBase::HandleDeath()`에 `DT_ItemBase`·`DT_Affixes`를 연동하여 장비 드랍 시 희귀도 추첨(`Magic`/`Rare`/`Unique`) 및 중복 스탯 배제 기반 접두/접미사 자동 부여 구현
  * **상하 분할 인벤토리·장비창 UI 및 서버 권한 착용 RPC 연동:** `WBP_Inventory` 계층을 상단 `CanvasPanel_Equipment`(`MainHand1SlotWidget`)와 하단 `12×5` `InventoryGridPanel`로 분리하고, 클릭 시 `Server_RequestEquipItem`/`Server_RequestUnequipItem` RPC를 통한 원자적 장착·해제 구현
  * **스탯·HUD 실시간 재계산 검증:** `UniqueBoss` 처치 후 획득한 장비 착용 시 `UMEOStatComponent::RecalculateAllStats()`가 `Stat.Life.Flat`·`Stat.Mana.Flat` 접사를 합산해 좌측 체력(`100 -> 120~124`)·마나(`50 -> 79`) 게이지에 즉시 반영하고 해제 시 원복되는 엔드-투-엔드 루프 검증
* **[에디터 통합 7부: 아이템 베이스 스탯·호버 툴팁·화폐 크래프팅 및 17슬롯 장비창·Dual Spec 스왑 UI 구축](./Docs/아이템_크래프팅_장비창_시스템_구현_명세서.md)**
  * **베이스 자체 스탯 & 로컬/글로벌 스탯 연산 확장:** `DT_ItemBase`에 무기 기초 피해·치명타·공격 속도, 방어구 방어도·회피·ES, 고정 속성(`Implicit`) 필드를 추가하고 `UMEOStatComponent::RecalculateAllStats()`에서 로컬 우선 연산 및 `Attack`/`Spell` 태그 분기 적용
  * **아이템 호버 툴팁 및 화폐 오브 크래프팅 UX 구현:** `UMEOItemTooltipWidget`으로 희귀도 테두리·베이스 스탯·접사 티어/롤링 수치를 출력하고, 화폐 오브 우클릭 진입 → `Shift+좌클릭` 연속 적용 → `Server_ApplyCurrency` 서버 검증 크래프팅 파이프라인 완성
  * **17슬롯 장비창 레이아웃 및 Dual Spec 무기 세트 전환 연출:** `SizeBox_Equipment(600×460)`와 `SizeBox_Grid(600×250)` 계층 고정으로 PIE 클리핑을 방지하고, 17개 슬롯 배치·양손 무기 제약·`WeaponSet1/2Button` 및 `Server_SwapWeaponSet` RPC 기반 PoE2 스타일 앞뒤 전환 연출 구현
* **[에디터 통합 8부: 아이템 태그 기반 부위별 접사 필터링 및 공격·주문 전투 파이프라인 연동](./Docs/아이템_태그_및_전투_스탯_파이프라인_연동.md)**
  * **아이템 태그(`ItemTags`) 기반 부위·무기군 접사 필터링 구축:** `FMEOItemBaseRow`에 `ItemTags` 및 태그 판별 헬퍼(`IsWeaponBase`, `IsCasterWeapon` 등)를 추가하고, `FMEOAffixTableRow`의 `AllowedItemTags`/`ForbiddenItemTags`를 드랍·화폐 크래프팅(`ApplyCurrencyOrb`, `ApplyVaalCorruption`) 전 구간에 연결하여 부위별 접사 제한 구현
  * **원소 저항 단위 통일 및 주문(`Spell`) 스킬 스탯 파이프라인 연동:** `%` 스탯을 소수점 비율(`0.0~1.0`) 규칙으로 통일하고 저항 태그를 `Stat.Resistance.*`로 단일화했으며, `MEOSkillComponent::BuildSkillDamagePacket()`에서 `Attack`/`Spell` 분기 안전장치 및 주문 전용 플랫·증가 피해 합산 연동
  * **캐스터 무기 툴팁 및 주문 스탯 한글 포맷 보완:** 물리 피해가 `0`인 완드·스태프에서 불필요한 `물리 피해: 0 - 0` 줄을 숨기고 `Stat.Resistance.*` 및 `Stat.Spell.*` 모디파이어 한글 출력 추가
* **[에디터 통합 9부: 패시브 트리 UI 연동 및 StatComponent 참조 꼬임 트러블슈팅](./Docs/패시브%20트리%20시스템%20구현%20및%20트러블슈팅%20문서.md)**
  * 공용(`Common`) 및 듀얼 무기 세트(`Weapon Set 1 / 2`) 분기 BFS 기반 패시브 트리(`UMEOPassiveTreeComponent`)와 `UMEOStatComponent` 실시간 스탯 재계산 파이프라인 연동
  * `DT_PassiveTree` 6종 노드 검증(`Node_Start`~`Node_Keystone1`) 및 체력 계산(`100 / 100` → `100 / 250`) 실시간 반영 확인
  * `AMEOPlayerCharacter::BeginPlay()` 내 `StatComponent` 참조 꼬임(`Stat=0`) 원인 분석 및 방어 코드·마스터 데이터 테이블 주입 보강
  * **증상 및 단계별 로그 추적:** 노드 클릭 시 포인트 차감 및 색상 변경은 정상이나 체력이 `100 / 100`으로 고정되는 현상을 `[MEO Alloc]`(`HasStat=1`) → `[MEO RecalcEnter]`(`PassiveDT=NULL`) → `[MEO CharBeginPlay]`(`Stat=0`) 순으로 추적
  * **`StatComponent` 포인터 `nullptr` 방어 및 테이블 주입 보강:** 블루프린트 CDO 직렬화 포인터 꼬임으로 인한 `StatComponent` 누락에 대응해 `AMEOPlayerCharacter::BeginPlay()`에 `FindComponentByClass<UMEOStatComponent>()` 방어 코드와 `AMEOGameMode`의 `PassiveTreeDataTable` 주입 추가
  * **실시간 스탯 반영 검증:** `Node_Life1`·`Node_Life2`·`Node_Keystone1` 활성 시 `FlatLife(+85)` 및 `IncLife(+0.35)` 연산이 HUD에 즉시 반영(`100 / 250`)됨을 확인
* **[에디터 통합 10부: 인벤토리 젬 장착 연동 및 SkillComponent 데이터 테이블 주입 트러블슈팅](./Docs/인벤토리%20젬%20장착%20연동%20및%20트러블슈팅.md)**
  * **스킬 메뉴 UI(`UMEOSkillMenuWidget`) 구현:** 0~8 슬롯 선택, 예상 소모량·보조 젬 링크 `[X]` 해제, 태그 호환성 기반 카탈로그 및 `RequestUnsocketGemToInventory` 반환 연동
  * **`UMEOInventorySlotWidget` 젬 구분 및 클릭 장착:** `bIsSkillGemItem`(청록색)·`bIsSupportGemItem`(보라색) 분기 추가 및 좌클릭 시 `RequestSocketGemFromInventory(ItemId, 0)` 호출 연동
  * **`AMEOGameMode`·`AMEOPlayerCharacter` 테이블 주입 정비:** `AMEOGameMode`에 `ActiveSkillDatTable`/`SupportGemDatTable` 및 Getter 추가, `RespawnPlayer()` 및 `AMEOPlayerCharacter::BeginPlay()` 내 `FindComponentByClass<UMEOSkillComponent>()` 방어 후 `SetSkillDataTables()` 주입
  * **PIE 검증 및 트러블슈팅:** `SkillComponent` 포인터 누락(`FAIL: DT=None`)과 `BP_MEOGameMode`의 `SupportGemDatTable` 공란 덮어쓰기 이슈를 해소하고, `Skill_Fireball` + `Support_AddedFire` 장착·투사체 발사·액티브 해제 및 인벤토리 반환 동작 확인
* **[에디터 통합 11부: WBP_MainHUD 하단 스킬 바 연동 및 쿨타임·자원 트러블슈팅](./Docs/WBP_MainHUD_하단_스킬_바_연동.md)**
  * **2단 하단 스킬 바 UI 분리 구현:** 기존 인벤토리·패시브 트리 패턴과 동일하게 `UMEOSkillSlotWidget`(`WBP_SkillSlot`, 64×64 `SizeBox`+`Overlay`)과 `UMEOSkillBarWidget`(`WBP_SkillBar`, 윗줄 `LMB`/`MMB`/`RMB` 3칸 + 아랫줄 `Q`/`E`/`R`/`F`/`C`/`V` 6칸)으로 분리하고 `WBP_MainHUD` 우측 마나 구체 옆에 연동
  * **`FMEOResourceCost::ManaCost` 컴파일 에러 수정:** `BaseCost * SupportCostMultiplier * (1 - CostReductionPercent)`로 최종 소모량을 산출하고 `EMEOResource::Mana`일 때만 마나 부족 체크용으로 캐싱하도록 수정
  * **`CachedBaseCooldowns` 누락 및 쿨타임 키 불일치 해결:** `ActiveSkillDataTable`에서 `BaseCooldown` 캐싱을 복구하고, `RefreshCooldownStates()`의 조회 키를 `MEOSkillComponent` 등록 형식(`Slot_%d_%s`)과 동일하게 통일해 PIE에서 쿨타임 감소(`7.2`초 등) 확인
  * **후속 이슈 기록:** 슬롯별 독립 쿨타임 정책 검토, 시전 시 마나 코스트 차감 및 리젠 점검(`RestoreResources` 음수 처리 등), `액티브 해제` 시 연결된 보조 젬 인벤토리 미반환 로직 보완 필요
* **[에디터 통합 12부: WBP_CharacterSheet 캐릭터 스탯 창 연동](./Docs/WBP_CharacterSheet_캐릭터_스탯_창_연동.md)**
  * **Zero-Tick 실시간 갱신 델리게이트 추가:** `UMEOStatComponent`에 `OnStatsRecalculated` 델리게이트를 추가하고 `OnRep_ResourcePool()`에서 브로드캐스트하여 장비 교체·무기 스왑·패시브 투자 시 UI가 즉시 갱신되도록 연동
  * **PoE2 레이아웃 기반 스탯 창 분리 구현:** `UMEOCharacterSheetWidget`(`WBP_CharacterSheet`)에 능력치·자원 요약·방어 요약·저항(2×2)·하단 상세 수치(`ScrollBox`) 5개 구역을 `BindWidgetOptional`로 구성하고 구역별 구분선 적용
  * **`WBP_MainHUD` 좌측 배치 및 ZOrder 분리:** `CharacterSheetWindowWidget`(`ZOrder: 0`)을 좌측에 배치하고 체력 바(`ZOrder: 10`)가 항상 앞에 표시되도록 구성, 기존 `IA_ToggleCharacterUI` 토글과 연동
  * **PIE 검증 완료:** `Item_IronSword` 장착 시 `Mana`(`50 → 79`), `Fire` 저항(`0% → 58%`) 및 마나 구체(`50 / 79`) 즉시 반영 확인
* **[에디터 통합 13부: QA 버그 픽스 및 패시브 트리 분기 리팩토링](./Docs/QA_버그픽스_및_패시브트리_리팩토링.md)**
  * **마나 차감 버그 수정 및 Zero-Tick 리젠 추가:** `UMEOStatComponent::RestoreResources()`의 음수 차감 무시 조건을 수정하고, `0.1초` `FTimerHandle` 기반 마나·생명력 자연 회복 로직(`HandleResourceRegenTick`) 추가
  * **중복 스킬 차단·공유 쿨타임 전환:** `SocketActiveSkill()`에서 동일 `ActiveSkillRowName` 중복 장착을 차단하고 쿨타임 키를 `ActiveSkillRowName` 기준으로 통일(`MEOSkillComponent`, `MEOSkillBarWidget`)
  * **액티브 해제 시 보조 젬 일괄 반환:** `Server_RequestUnsocketGemToInventory_Implementation()`에서 액티브 해제 시 `LinkedSupportGemRowNames`를 순회해 연결된 보조 젬까지 인벤토리로 반환하도록 보완
  * **패시브 트리 Dual Spec 분기 규칙 정상화:** `GatherNodeSetForBranch()`에서 공용 모드의 무기 세트 경로 연결을 차단하고, `CanAllocateNode()` 전체 배열 중복 검사 및 `HandleNodeRightClicked()` 현재 모드 전용 환불로 수정하여 PIE 검증 완료
* **[에디터 통합 14부: LMB 상호작용 우선 분기, IA_Skill 정리 및 상단 몬스터 타겟 프레임(`WBP_MonsterInfo`) 연동](./Docs/개발%20기록%20(입력%20&%20HUD%20타겟%20프레임).md)**
  * **`LMB` 상호작용 우선 분기 및 자동 접근 루팅:** `IA_Interact`(F키)를 분리하고 `HandleSkillSlotInput(0)`에서 `AMEOLootItemActor`를 우선 판정해, 사거리(`200.0f`) 밖일 경우 `PendingInteractTarget` 기반 자동 접근 후 루팅(이동·구르기·타 스킬 입력 시 캔슬) 구현
  * **`IA_Skill` 입력 정리 (단축키 7칸 / 스킬 메뉴 9칸):** `IMC_MEODefault`를 `IA_Skill_0~6`(`LMB`/`MMB`/`RMB`/`Q`/`E`/`R`/`F`)으로 정리하고, `WBP_SkillBar`의 7~8번 슬롯은 `BindWidget` 안전성을 위해 `Collapsed` 처리
  * **상단 중앙 몬스터 타겟 프레임(`UMEOMonsterInfoWidget`) 구현:** 등급별 색상·이름/레벨·HP/ES 실시간 바를 분리하고, **마우스 호버 → 최근 타격 대상(4초 유지) → 보스(`UniqueBoss`) 고정** 우선순위 로직(`ResolveTargetMonsterForHUD`) 연동
  * **중복 타격 및 독립 카메라 폴백 해결:** `AMEOPlayerCharacter::HandleSkillExecuted()` 내 투사체 경로의 `Super::` 호출 제거로 중복 데미지를 해결하고, `NotifyMonsterHitToController()`에 `GetFirstPlayerController()` 폴백을 추가해 노멀 몬스터 타격 유지 동작 복구
* **[에디터 통합 15부: 레벨 이동·세션 판정 및 플레이어 데이터 영구 동기화 트러블슈팅](./Docs/레벨_이동_세션_판정_및_플레이어_데이터_동기화.md)**
  * **맵 클리어/실패 판정 파이프라인 연결:** `AMEOGameMode::BeginPlay()`에서 희귀/보스 목표를 `UMEOMapManagerSubsystem`에 등록하고, `HandleMonsterLootDropped()`의 처치 보고를 `DroppedItems.IsEmpty()` 체크보다 선행 호출하며, `HandlePlayerDeath()`에서 포탈 차감(`ConsumePortal()`) 연동
  * **독립 카메라 구조 역동기화 및 저장 통일:** `BackupStateToPlayerState()`에 `Owner`(`AController`) 경유 `PlayerState` 조회 폴백을 추가하고, `AMEOGameMode::SavePlayerProgressBeforeTravel()`을 신설해 `AMEOPortalActor::Interact()`에서 포탈 차감 여부와 무관하게 `OpenLevel` 직전 항상 저장되도록 통일
  * **신규 시작 아이템 이전 및 중복 적재 버그 수정:** `BP_MEOPlayerCharacter::BeginPlay`의 테스트 지급 노드를 `AMEOGameMode::PostLogin()`(`StartingItemRowNames`, `GridPosition = (-1, -1)`)으로 이전하고, `UMEOInventoryComponent::RestoreInventoryFromSave()`의 `InventoryItems.Empty()` 누락으로 인한 2배 중복 적재 해결
  * **패시브/스킬 복원 타이밍 교정:** `AMEOPlayerCharacter::BeginPlay()` 말미 스탯 재계산을 보강해 `PassiveDT=NULL` 이슈를 해소하고, `InitializeFromPlayerState()` 최상단에서 `StatComponent`·`SkillComponent`를 조기 확보해 `L_CombatMap` 진입 후 스킬·장비·인벤토리·체력 유지 검증 완료
* **[에디터 통합 16부: 맵 루프 전리품 스냅샷 & 사망 복귀 UI 연동](./Docs/맵%20루프%20전리품%20스냅샷%20&%20사망%20복귀%20UI%20연동%20개발%20로그.md)**
  * **처치 목표 중복 차감 제거(SSOT):** `AMEOGameMode::HandleMonsterLootDropped()` 내 처치/목표 차감 블록을 제거하고 바닥 전리품 스폰(`SpawnActor`)만 담당하도록 분리하여 `MEOMonsterBase::HandleDeath()`로 일원화
  * **전리품 스냅샷 덮어쓰기 방지:** `SavePlayerProgressBeforeTravel()` 조건에 `bIsTargetCombatLevel &&`를 추가해 은신처(`L_Hideout`)에서 전투맵(`L_CombatMap`)으로 나갈 때 빈 바닥 목록으로 덮어써지는 문제 해결
  * **독립 카메라 구조 사망 파이프라인 연결:** `AMEOPlayerCharacter::HandleDeath()`에서 `GetOwner()`로 컨트롤러를 확보한 뒤 `AMEOGameMode::HandlePlayerDeath()`를 호출해 `[MapDeath]` 미출력 및 UI 미표시 해결
  * **사망 UI 및 포탈 차감 루프 PIE 검증:** `Client_ShowDeathScreen`·`AMEOHUD::ShowDeathScreen()`·`WBP_DeathScreen` 연동으로 남은 포탈 수(`4 → 3 → 1 → 맵 실패`), 전리품 유지 및 신규 경로석 초기화 동작 확인
* **[에디터 통합 17부: 레벨 이동 시 체력·마나·스킬 쿨타임 유지 및 초기 스폰 풀피 보정](./Docs/레벨_이동_자원_및_쿨타임_동기화_트러블슈팅.md)**
  * **레벨 이동 간 임시 상태 백업/복원:** `UMEOGameInstance`에 `bHasPendingTravelVitals`, `PendingTravelHealth/Mana/EnergyShield`, `PendingTravelCooldowns`를 추가해 `OpenLevel` 직전(`SavePlayerProgressBeforeTravel`) 생존 시 잔여 자원과 `ActiveSkillRowName` 기준 남은 쿨타임을 백업하고, 새 월드 `InitializeFromPlayerState()`에서 복원(`StartCooldown` + `Empty()`)
  * **`BeginPlay()` 덮어쓰기 차단 및 오타 수정:** `UMEOStatComponent`에 `bResourcesInitialized` 플래그를 추가해 복원 직후 `BeginPlay()`가 `BaseMaxHealth(100)` / `BaseMaxMana(50)`으로 초기화하는 문제를 막고, `PendingTravelCooldowns.IsEmpty();` 오타를 `Empty();`로 수정
  * **테이블 주입 타이밍 클램핑 해결:** `PassiveTreeDataTable`·`ItemBaseDataTable` 반영 전 `MaxHealth(100)`에 값이 잘리는 현상을 `bPendingFillToMax`, `bPendingRestoreResources` 보류 플래그로 해결해 `RecalculateAllStats()` 직후 최종 `Max` 기준으로 적용되도록 교정
  * **PIE 검증 완료:** 최초 접속·사망 복귀 시 최종 최대치(`204 / 204`, `50 / 50`) 스폰 및 포탈 왕복 시 잔여 체력·마나·스킬 쿨타임 유지 확인
* **[에디터 통합 18부: 은신처 창고(1탭) & 인벤토리 드래그 앤 드롭·바닥 버리기 구현](./Docs/[Stash%20UI]%20은신처%20창고(1탭)%20&%20인벤토리%20드래그%20앤%20드롭%20구현%20로그.md)**
  * **은신처 창고(1탭) 영속성 및 공용 이동 파이프라인:** `AMEOPlayerState::StashItemsData`·`FMEOSaveGameData::SavedStashItems`로 레벨 이동/재접속 간 데이터를 유지하고, `AMEOStashActor`(`IMEOInteractableInterface`) 거리 검증 후 `Client_OpenStashUI()`로 창고·인벤토리를 동시 오픈하며 `Server_RequestMoveItemBetweenContainers`로 인벤토리(12×5)·창고(12×12)·장비창(17슬롯) 이동을 통합
  * **6방향 드래그 앤 드롭 및 바닥 버리기 연동:** `UMEOItemDragDropOperation` 페이로드를 기반으로 인벤토리·창고 내부 이동, 인벤토리↔창고, 장비창↔창고 이동을 연결하고, 빈 화면 드롭 시 `NativeOnDragCancelled()` → `Server_RequestDropItemToGround` → `AMEOGameMode::SpawnLootItemsAtLocation`으로 스폰 창구를 일원화
  * **장비창 ↔ 창고 이동 및 버리기 미작동 트러블슈팅:** `MEOInventorySlotWidget::NativeOnDrop` 4·5번 분기를 공용 이동 RPC로 교체하고 서버에 `Equipment ↔ Stash` 분기를 추가했으며, `NativeOnDragCancelled`의 `GetOwningLocalPlayer()` 오타(`nullptr` 반환)를 `GetOwningPlayer()`로 수정해 정상 동작 확인
* **[에디터 통합 19부: [World/Interact] Phase 1 핵심 인터랙션 오브젝트 및 체크포인트 부활 파이프라인](./Docs/World_Interact_Phase1_핵심_인터랙션_오브젝트.md)**
  * **공용 인터페이스 & 상태 스냅샷 SSOT 구축:** `IMEOInteractableInterface` 기반 서버 거리 검증 상호작용 구조를 통일하고, `FMEOInteractableSnapshot`(`bOpened`/`bActivated`/`bCleared`) 및 `LastActiveCheckpointId`를 `UMEOMapManagerSubsystem`에 연동해 레벨 전환 후 상태 유지 구현
  * **Phase 1 핵심 액터 6종 통합:** `AMEOWellActor`(HP/MP/ES 회복), `AMEOStashActor`(공용 보관함 연동), `AMEOTrainingDummy`(맵 목표·스냅샷 제외), `AMEOChestActor`(열림 유지 및 드랍), `AMEODoorActor`(열림 유지 및 콜리전 전환), `AMEOCheckpointActor`(활성화·회복·마지막 부활 지점 등록) 구현
  * **체크포인트 부활 및 사망 화면 단일 버튼 분기:** `AMEOHUD::ShowDeathScreen(RemainingPortals, bMapFailed, bHasActiveCheckpoint)` / `HideDeathScreen()` 확장과 `BP_MEOHUD`의 `IsCheckPointRespawn`(`!bMapFailed && bHasActiveCheckpoint`) 조건을 통해, `WBP_DeathScreen` 단일 버튼(`bShouldRespawnAtCheckpoint`)으로 체크포인트 부활과 은신처 복귀를 상호 배타적으로 분기하고 PIE 검증 완료

---

## 3. C++ 소스 코드 구조 (`Source/MEO_ProjectV2/`)

* **`DataStruct/`**
  * `MEODataTypes.h`: 공용 열거형(`EMEOUIWindowType`, `EMEOEquipmentSlot`, `EMEOPassiveNodeType`), 마스터 아이템(무기·방어구 기초 스탯·고정 속성·`ItemTags` 분류 헬퍼 포함)/패시브 노드 테이블 행(`FMEOItemBaseRow`, `FMEOPassiveNodeTableRow`) 및 세이브/인벤토리/스킬 소켓 직렬화 구조체
  * `MEOCombatTypes.h`: 5대 피해 속성(`EMEODamageType`), 데미지 패킷(`FMEODamagePacket`), 자원 풀(`FMEOResourcePool`), 상태이상·쿨타임·트리거 구조체 및 액티브/보조 젬 데이터 테이블 행(`FMEOActiveSkillTableRow`, `FMEOSupportGemTableRow`)
  * `MEOItemTypes.h`: 아이템 희귀도(`EMEOItemRarity`), 접사 슬롯(`EMEOAffixSlot`), 화폐 유형(`EMEOCurrencyType`), 부위별 허용/금지 태그(`AllowedItemTags`/`ForbiddenItemTags`) 포함 접사 테이블 행(`FMEOAffixTableRow`) 및 루트 테이블 구조체
  * `MEOWorldTypes.h`: 구역 상태(`EMEOZoneState`), 경로석 인스턴스 데이터(`FMEOWaystoneMapData`), 맵 진행도(`FMEOMapProgressData`), 인터랙션 상태 스냅샷(`FMEOInteractableSnapshot`) 및 퀘스트 상태·목표 추적 구조체
* **`GameMode/`**: 세션 코어(`MEOGameMode` — 목표 집계·포탈 차감·`SavePlayerProgressBeforeTravel`·`StartingItemRowNames`·`SpawnLootItemsAtLocation`·상자/체크포인트 등록 및 부활 좌표 복원 포함, `MEOGameState`, `MEOPlayerState` — `StashItemsData` 보관 포함), Enhanced Input 기반 트윈스틱 입력/장비·화폐 크래프팅·무기 세트 스왑·공용 컨테이너 이동(`Server_RequestMoveItemBetweenContainers`)·바닥 버리기(`Server_RequestDropItemToGround`)·체크포인트 부활(`RequestRespawnAtCheckpoint`)·루팅 RPC 제어(`MEOPlayerController`), 독립 카메라(`MEOCameraPawn`), 뷰 매니저(`MEOHUD` — 사망 화면 표시/숨김 및 체크포인트 부활 가능 여부 전달 포함)
* **`SaveGame/`**: 로컬 바이너리 직렬화(`MEOSaveGame`) 및 앱 생명주기 데이터 캐싱·레벨 이동 간 임시 자원/쿨타임 백업(`MEOGameInstance`)
* **`SubSystem/`**
  * `MEODamageSubsystem`: 6단계 데미지 파이프라인 연산 엔진 (`UWorldSubsystem`)
  * `MEOResourceSubsystem`: 스킬 자원 차감 및 정신력(Spirit) 점유 관리 (`UWorldSubsystem`)
  * `MEODiceSubsystem`: `FRandomStream` 기반 주사위, 엔트로피 불운 방지, 가중치 추첨 엔진 (`UWorldSubsystem`)
  * `MEOAilmentSubsystem`: 6대 상태이상 판정 및 DoT/CC 틱 매니저 (`UTickableWorldSubsystem`)
  * `MEOTimeSubsystem`: 스킬 쿨타임, 행동 속도 배율 및 히트스톱 제어 매니저 (`UTickableWorldSubsystem`)
  * `MEOTriggerSubsystem`: 전투 이벤트 기반 메타 젬 자동 시전 및 재귀 차단 매니저 (`UWorldSubsystem`)
  * `MEODropSubsystem`: IIQ/IIR 기반 루트 드랍, 희귀도 추첨 및 `DT_Affixes`·`TargetItemTags` 기반 접사 롤링 엔진 (`UWorldSubsystem`)
  * `MEOEconomySubsystem`: 7대 화폐 오브 크래프팅 및 장비 태그 기반 타락 변이 엔진 (`UWorldSubsystem`)
  * `MEOMapManagerSubsystem`: 경로석 인스턴스, 전역 모디파이어, 포탈, 맵 클리어 진행도 및 인터랙션 상태(`InteractableStates`, `LastActiveCheckpointId`) 매니저 (`UGameInstanceSubsystem`)
  * `MEOQuestSubsystem`: 캠페인·엔드게임 퀘스트 상태 전이 및 다중 목표 추적 엔진 (`UWorldSubsystem`)
  * `MEOPoolingSubsystem`: 월드 서브시스템 기반 액터 풀링 매니저 (`UWorldSubsystem`)
* **`Component/`**
  * `MEOStatComponent`: 태그 기반 전투 스탯 집계(로컬 우선 연산 및 `Stat.Resistance.*` 소수점 비율 통합), 자원 풀 관리(지연 풀피/복원 보정 `FillResourcesToMax`/`ApplyRestoredResources` 및 `BeginPlay` 덮어쓰기 방지 포함) 및 Dual Spec 무기 세트 전환 컴포넌트 (`UActorComponent`)
  * `MEOInventoryComponent`: 2D 격자(12×5) 공간 관리, 17슬롯 장비 착용·교체·슬롯 자동 매핑·양손 무기 제약, `ItemBaseDataTable` 연동 화폐 크래프팅 및 세이브 직렬화 컴포넌트 (`UActorComponent`)
  * `MEOPassiveTreeComponent`: 패시브 스킬 트리 그래프 검증, Dual Spec 분기 포인트 배분 및 세이브 직렬화 컴포넌트 (`UActorComponent`)
  * `MEOSkillComponent`: 액티브/보조 젬 소켓 링크 검증, 스킬 시전·정신력 오라 토글, `Attack`/`Spell` 분기 데미지 패킷 조립 및 메타 트리거 동기화 컴포넌트 (`UActorComponent`)
* **`UI/`**
  * `UMEOMainHUDWidget`: 체력·마나·에너지 보호막 게이지 및 `SkillBarWidget` 바인딩, 토글형 패널 가시성 제어 최상위 HUD 위젯 (`UUserWidget`)
  * `UMEOInventoryWidget`: 상단 17개 장비 슬롯(`CanvasPanel_Equipment`) 및 하단 `UniformGridPanel` 기반 12×5(60칸) 동적 슬롯 생성·크래프팅 모드·Dual Spec 무기 세트 전환 연출 위젯 (`UUserWidget`)
  * `UMEOInventorySlotWidget`: 일반 격자 슬롯·장비 슬롯 겸용 초기화, 점유 상태 시각화, 좌/우클릭 장착·해제·화폐 적용 요청, 드래그 앤 드롭(`NativeOnDrop`·`NativeOnDragCancelled` 바닥 버리기) 및 호버 툴팁 바인딩 위젯 (`UUserWidget`)
  * `UMEOStashWidget`: 은신처 공용 창고 12×12 2D 격자 UI 위젯 (`UUserWidget`)
  * `UMEOItemDragDropOperation`: 드래그 시 출발 컨테이너(`SourceContainer`), `ItemInstanceId`, `SourceEquipSlot`을 유지하는 드래그 앤 드롭 페이로드 (`UDragDropOperation`)
  * `UMEOItemTooltipWidget`: 희귀도별 색상 테두리·베이스 스탯·고정 속성(`Implicit`)·접두/접미사 티어 및 롤링 수치·주문/저항 한글 포맷 출력 툴팁 위젯 (`UUserWidget`)
  * `MEOPassiveTreeWidget`: `DT_PassiveTree` 노드 배치, 포인트 모드(`Com / Set I / Set II`) 전환 및 투자/환불 요청 위젯 (`UUserWidget`)
  * `MEOSkillMenuWidget`: `0~8`번 퀵슬롯 목록, 선택 슬롯 상세·예상 소모량, 보조 젬 링크 `[X]` 해제 및 태그 호환성 기반 젬 카탈로그 위젯 (`UUserWidget`, 경량 `UMEOSkillMenuActionButton` 포함)
  * `MEOSkillSlotWidget`: 단일 스킬 슬롯의 아이콘·이름·레벨·키 바인드·마나 소모량·오라 활성·쿨타임 게이지·마나 부족 오버레이 표현 위젯 (`UUserWidget`)
  * `MEOSkillBarWidget`: 9개(`0~8`) 스킬 슬롯 컨테이너, `UMEOSkillComponent`·`UMEOStatComponent` 델리게이트 구독 및 쿨타임(`UMEOTimeSubsystem`) 실시간 갱신 위젯 (`UUserWidget`)
  * `MEOCharacterSheetWidget`: 능력치·자원·방어·저항·상세 전투 스탯을 `OnStatsRecalculated` 기반으로 실시간 표시하는 좌측 캐릭터 스탯 창 위젯 (`UUserWidget`)
  * `MEOMonsterInfoWidget`: 상단 중앙 몬스터 타겟 프레임(등급·이름/레벨·HP/ES 게이지 및 Affix/디버프 아이콘 컨테이너) 전담 위젯 (`UUserWidget`)
* **`Character/`**
  * `AMEOCharacterBase`: 플레이어·몬스터 공용 전투 베이스 캐릭터 (`ACharacter`)
  * `AMEOPlayerCharacter`: 인벤토리·패시브·스킬 통합 플레이어 캐릭터, `PlayerState` 양방향 동기화·레벨 이동 잔여 자원/쿨타임 복원(`InitializeFromPlayerState`) 및 `Owner` 기반 사망 처리 위임 액터 (`AMEOCharacterBase`)
  * `AMEOMonsterBase`: 등급·레벨 기반 스탯 스케일링, 근접·원거리 전투 판정 및 사망 시 맵 진행도·루트·접사 드랍 연동 몬스터 베이스 (`AMEOCharacterBase` 상속)
* **`AI/`**
  * `AMEOMonsterAIController`: 서버 권한 기반 블랙보드·비헤이비어 트리 초기화 및 사망 시 AI 로직 중단 컨트롤러 (`AAIController`)
  * `UMEOBTService_UpdateTarget`: 주기적 타겟 탐색 및 공격 사거리 판정 블랙보드 갱신 서비스 (`UBTService`)
  * `UMEOBTTask_AttackTarget`: 사거리 내 타겟 공격 실행 태스크 노드 (`UBTTaskNode`)
* **`Combat/`**
  * `AMEOProjectileBase`: 오브젝트 풀링 기반 직격·관통·유도·광역 폭발 전투 투사체 액터 (`AActor`)
* **`World/`**
  * `IMEOInteractableInterface`: 모든 월드 상호작용 오브젝트의 공용 인터페이스 (`CanInteract`, `GetInteractRange`, `Interact`)
  * `AMEOLootItemActor`: 월드 바닥 전리품 시각화, 네트워크 데이터 복제 및 서버 거리 검증 루팅 액터 (`AActor`)
  * `AMEOPortalActor`: 레벨 이동(`OpenLevel`) 상호작용, 포탈 차감 분기 및 이동 직전 진행도 저장 연동 포탈 액터 (`AActor`)
  * `AMEOWellActor`: 은신처에서 상호작용 시 HP/MP/ES를 전체 회복하는 우물 액터 (`AActor`)
  * `AMEOStashActor`: `IMEOInteractableInterface` 상속, 서버 거리 검증 후 창고·인벤토리 UI를 동시 오픈(`Client_OpenStashUI`)하는 은신처 공용 창고 액터 (`AActor`)
  * `AMEOTrainingDummy`: 데미지·상태이상 확인용 훈련 허수아비(맵 목표 집계·스냅샷 제외) 액터 (`AMEOMonsterBase`)
  * `AMEOChestActor`: `bOpened` 상태 스냅샷 유지 및 `OnChestLootDropped` 드랍 연동 전투맵 상자 액터 (`AActor`)
  * `AMEODoorActor`: `bOpened` 상태 스냅샷 유지 및 콜리전 제어 연동 전투맵 문 액터 (`AActor`)
  * `AMEOCheckpointActor`: 활성화 시 HP/MP/ES 회복 통합 및 `LastActiveCheckpointId`·부활 좌표 등록 체크포인트 액터 (`AActor`)

---

## 4. 형상 관리 규칙

* **Branch:** `main`(빌드 무결성 유지) / `feature/*`(기능 단위 개발)
* **Commit:** Conventional Commits (`feat:`, `fix:`, `refactor:`, `docs:`, `perf:`) 준수