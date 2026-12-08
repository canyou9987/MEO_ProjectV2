# Layer 4 (4부): 몬스터 캐릭터 및 전투·진행도 연동 명세

## 1. 개요 (Overview)

* **핵심 클래스:** `AMEOMonsterBase` (`AMEOCharacterBase` 상속)
* **연동 클래스:** `UMEOStatComponent`, `UMEOSkillComponent`, `AMEOProjectileBase`, `UMEOPoolingSubsystem`, `UMEOMapManagerSubsystem`, `UMEODropSubsystem`
* **핵심 역할:**
  * 플레이어와 동일한 전투 베이스(`AMEOCharacterBase`) 위에서 동작하며, 등급(`Normal`, `Magic`, `Rare`, `UniqueBoss`)과 레벨에 따른 스탯 스케일링을 `UMEOStatComponent` 태그 파이프라인으로 통합 처리
  * 데이터 테이블(`DT_ActiveSkills`) 기반 원거리 투사체 풀 발사 및 근접 범위 오버랩 타격(`ExecuteMeleeArcHit`) 분기 구현
  * 진영(`EMEOCharacterFaction`) 판별을 통해 투사체 및 근접 공격의 몬스터 간 팀킬(Friendly Fire) 원천 차단
  * 사망 시 `UMEOMapManagerSubsystem`에 희귀/보스 처치 진행도를 보고하고, 맵·플레이어·몬스터 등급의 IIQ/IIR을 합산해 `UMEODropSubsystem` 전리품 추첨 이벤트를 발행하는 엔드투엔드 파이프라인 구축

---

## 2. 아키텍처 및 데이터 흐름

```mermaid
flowchart LR
    subgraph Init ["1. 스폰 및 초기화 (Server)"]
        direction TB
        I1["BeginPlay()"] --> I2{"HasAuthority()?"}
        I2 -- "No" --> I3["클라이언트 복제 대기"]
        I2 -- "Yes" --> I4["InitializeMonster()<br/>등급별 체력/방어/저항 스케일링"]
        I4 --> I5["UMEOStatComponent 주입 및<br/>0번 기본 스킬 장착"]
    end

    subgraph Combat ["2. AI 전투 및 팀킬 차단"]
        direction TB
        C1["TryAttackCurrentTarget()"] --> C2{"ProjectileClass<br/>존재 여부?"}
        C2 -- "Yes (원거리)" --> C3["UMEOPoolingSubsystem<br/>투사체 대여 및 발사"]
        C3 --> C4{"IsVaildEntryTarget()<br/>적대 진영 여부?"}
        C4 -- "Same/Neutral" --> C5["팀킬 차단 (통과)"]
        C4 -- "Enemy" --> C6["피격 정산 / 관통·폭발"]
        C2 -- "No (근접)" --> C7["ExecuteMeleeArcHit()<br/>전방 구체 오버랩 타격"]
    end

    subgraph Death ["3. 사망 및 진행도·드랍 연동"]
        direction TB
        D1["HandleDeath() 진입"] --> D2["Super::HandleDeath()<br/>충돌 해제 및 이동 정지"]
        D2 --> D3{"몬스터 등급 분기"}
        D3 -- "Rare" --> D4["NotifyRareMonsterKilled()"]
        D3 -- "UniqueBoss" --> D5["NotifyMapBossDefeated()"]
        D3 -- "Normal/Magic" --> D6["IIQ/IIR 컨텍스트 조립"]
        D4 --> D6
        D5 --> D6
        D6 --> D7["UMEODropSubsystem<br/>GenrateLootDrops() 추첨"]
        D7 --> D8["OnMonsterLootDropped 발행<br/>및 시체 정리 타이머 예약"]
    end

    Init --> Combat --> Death
```

---

## 3. 클래스 구조 및 주요 API 명세

```mermaid
classDiagram
    class AMEOCharacterBase {
        #UMEOStatComponent* StatComponent
        #UMEOSkillComponent* SkillComponent
        +ReceiveDamagePacket(FMEODamagePacket&) bool
        #HandleSkillExecuted(...) void
        #HandleDeath(AActor*) void
    }

    class AMEOPlayerCharacter {
        -UMEOInventoryComponent* InventoryComponent
        -UMEOPassiveTreeComponent* PassiveTreeComponent
        +ExecuteSkillCastFromController(...) bool
        +ExecuteDodgeRoll(FVector) bool
    }

    class AMEOMonsterBase {
        -EMEOCharacterFaction Faction
        -EMEOMonseterRarity MonsterRarity
        -int32 MonsterLevel
        +InitializeMonster(int32, EMEOMonseterRarity) void
        +FindNearestPlayerTarget() AActor*
        +TryAttackCurrentTarget() bool
        +GetFaction() EMEOCharacterFaction
    }

    AMEOCharacterBase <|-- AMEOPlayerCharacter : 상속
    AMEOCharacterBase <|-- AMEOMonsterBase : 상속
```

### 3.1 열거형 및 이벤트 델리게이트 (`MEOMonsterBase.h`)

| 식별자 | 타입 | 설명 |
| :--- | :--- | :--- |
| `EMEOCharacterFaction` | `enum class` | 캐릭터 진영 구분 (`Player`, `Enemy`, `Neutral`) — 투사체 및 범위 공격 아군 오사 방지용 |
| `EMEOMonseterRarity` | `enum class` | 몬스터 등급 구분 (`Normal`, `Magic`, `Rare`, `UniqueBoss`) — 스탯 배율, 맵 목표, 드랍 보정 기준 |
| `OnMonsterLootDropped` | `Multicast Delegate` | 전리품 추첨 완료 시 `(DeadMonster, DropLocation, DroppedItems)`를 전리품 스폰 매니저에 통지 |

### 3.2 `AMEOMonsterBase` 주요 멤버 및 메서드

| 멤버 / 메서드명 | 접근 수준 | 역할 |
| :--- | :--- | :--- |
| `InitializeMonster` | `public` | 레벨·등급 배율을 가상 스탯 모디파이어로 변환해 `UMEOStatComponent`에 주입하고 기본 공격 스킬 소켓팅 |
| `FindNearestPlayerTarget` | `public` | `AggroRadius` 반경 내 생존한 플레이어를 2D 제곱 거리 비교로 탐색하여 `CurrentAggroTarget` 갱신 |
| `TryAttackCurrentTarget` | `public` | 어그로 대상 유효성 검증 후 2D 평면 회전 정렬 및 0번 스킬 슬롯 시전 시도 |
| `HandleSkillExecuted` | `protected` | 스킬 데이터 테이블의 `ProjectileClass` 유무에 따라 투사체 풀 발사 또는 근접 타격(`ExecuteMeleeArcHit`) 분기 |
| `ExecuteMeleeArcHit` | `protected` | 몬스터 전방 `MeleeAttackRange * 0.6f` 지점에 `MeleeHitRadius` 구체 오버랩을 수행해 플레이어 진영 타격 |
| `HandleDeath` | `protected` | 부모 사망 처리 후 맵 클리어 진행도 보고, IIQ/IIR 기반 전리품 추첨 브로드캐스트, 시체 정리 타이머 가동 |
| `GetFaction` | `public` | 외부 투사체(`AMEOProjectileBase`) 및 범위 판정에서 적대 진영 여부를 판별하기 위한 조회용 Getter |

---

## 4. 구현 상세 Q&A (`MEOMonsterBase.cpp`)

### Q1. 몬스터의 스탯을 별도 변수로 직접 더하지 않고 가상 장비 모디파이어(`VirtualMonsterModItem`)로 조립해 `UMEOStatComponent::RecalculateAllStats()`에 넘긴 이유는 무엇인가요?
* 플레이어와 몬스터가 완전히 동일한 스탯 계산 파이프라인(`Stat.Life.Flat`, `Stat.Armor.Flat`, `Stat.FireRes.Percent` 등)과 방어 감쇄 공식(`UMEODamageSubsystem`)을 공유하도록 **단일 진실 공급원(SSOT)**을 유지하기 위함입니다.
* 추후 희귀(Rare) 몬스터에 *"추가 화염 피해"*, *"원소 저항 증가"* 같은 무작위 몬스터 접사(Monster Mod)를 부여할 때도 `VirtualMonsterModItem.Modifiers`에 접사 태그만 추가하면 별도 예외 로직 없이 즉시 전투 공식에 반영됩니다.

### Q2. `FindNearestPlayerTarget()`에서 거리 비교 시 `FVector::Dist2D` 대신 `FVector::DistSquared2D`와 `FMath::Square(AggroRadius)`를 사용하는 이유는 무엇인가요?
* 다수의 몬스터가 주기적으로 주변 플레이어를 탐색하는 핵앤슬래시 환경에서 매번 제곱근(`Sqrt`) 연산을 수행하면 CPU 부하가 누적됩니다.
* 어그로 반경 판정은 원형(Circle) 범위이므로 양변을 제곱한 값($\Delta x^2 + \Delta y^2 \le R^2$)으로 비교하면 수학적으로 완전히 동일한 원형 판정을 유지하면서 `Sqrt` 연산 비용을 제거할 수 있습니다.

### Q3. 몬스터 사망 시 전리품 액터를 `AMEOMonsterBase` 내부에서 직접 스폰하지 않고 `OnMonsterLootDropped` 델리게이트로 위임한 이유는 무엇인가요?
* 몬스터 클래스가 월드 바닥에 떨어지는 3D 루트 아이템 액터 클래스, 아이템 희귀도/접사 롤링 데이터 테이블(`DT_Affixes`), 아이템 필터 UI 규칙까지 모두 직접 참조하면 도메인 결합도가 과도해집니다.
* 따라서 몬스터는 **사망 시점의 좌표와 기본 드랍 결과만 이벤트로 발행**하고, 실제 장비 희귀도(`RollItemRarity`)·접사 롤링(`RollRandomAffixFromTable`) 및 월드 액터 스폰은 전리품 매니저(`AMEOGameMode` 등)가 구독해 처리하도록 책임을 분리했습니다.