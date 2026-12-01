# Layer 3 (1부): 캐릭터 전투 스탯 및 런타임 자원 관리 컴포넌트 명세 (`UMEOStatComponent`)

`UMEOStatComponent`는 플레이어 캐릭터와 몬스터 액터에 부착되어 장착 장비의 접사(`Modifiers`)와 패시브 트리의 스탯 태그(`StatTag`)를 집계하고, 이를 **Layer 2 서브시스템(`UMEODamageSubsystem`, `UMEOResourceSubsystem`)이 즉시 소비할 수 있는 전투 스냅샷(`FMEOCombatStatSnapshot`)과 런타임 자원 풀(`FMEOResourcePool`)로 변환**하는 액터 컴포넌트입니다.

`Tick()`을 비활성화(`bCanEverTick = false`)한 이벤트 기반 재계산 구조를 채택하여 매 프레임 연산 비용을 제거했으며, 서버 권한(`HasAuthority()`) 연산과 `ReplicatedUsing` 델리게이트 브로드캐스트를 통해 멀티플레이 동기화 및 UI HUD 바인딩을 일원화했습니다.

---

## 1. 스탯 및 자원 핵심 데이터 구조 (`MEOCombatTypes.h`)

| 구조체 / 열거형 | 구분 | 주요 필드 및 역할 |
| :--- | :--- | :--- |
| **`FMEOCombatStatSnapshot`** | `Struct` | • 공격자·방어자 통합 전투 스냅샷 (`AccuracyRating`, `CriticalStrikeChance`, `CriticalDamageMultiplier`, `IncreasedDamagePercent`, `MoreDamageMultiplier`, `ElementalPentration`, `Armor`, `EvasionRating`, `Resitances`, `CurrentEnergyShield`) |
| **`FMEOResourcePool`** | `Struct` | • 액터의 실시간 생존·시전 자원 풀 (`CurrentHealth`/`MaxHealth`, `CurrentMana`/`MaxMana`, `CurrentEnergyShield`/`MaxEnergyShield`, `MaxSpirit`/`ReservedSpirit`) |
| **`FMEODamagePool`** | `Struct` | • 5대 속성(`Physical`, `Fire`, `Cold`, `Lightning`, `Chaos`)별 플랫 추가 피해 및 저항·증가율 컨테이너 |

---

## 2. 클래스 및 주요 API 종합 명세표

| 구분 | 항목명 | 시그니처 / 타입 | 핵심 역할 및 동작 방식 |
| :--- | :--- | :--- | :--- |
| **컴포넌트** | `UMEOStatComponent` | `UActorComponent` | • 서버 권한 환경에서 태그 기반 스탯 집계, 전투 스냅샷 캐싱, 자원 증감 및 사망 판정 관리 |
| **전체 스탯 재계산** | `RecalculateAllStats()` | `void (EquippedItems, ActivePassiveNodes)` | • 장비 교체, 크래프팅, 패시브 노드 변경 시 활성 무기 세트의 접사를 집계하여 최대 자원 및 전투 스냅샷 재구축 |
| **무기 세트 전환** | `SetActiveWeaponSet()` | `void (int32 NewWeaponSetIndex)` | • Dual Spec 1번/2번 무기 세트(`ActiveWeaponSet`) 전환 및 스탯 재계산 트리거 |
| **피해 반영 및 사망** | `ApplyMitigatedDamage()` | `void (float HealthDamage, float EnergyShieldDamage)` | • 데미지 파이프라인 연산 결과에 따라 ES와 생명력을 차감하고, 생명력 `0` 도달 시 `HandleDeath()` 호출 |
| **자원 회복** | `RestoreResources()` | `void (float Health, float Mana, float ES)` | • 플라스크 사용, 재생, 흡수(Leech) 효과를 최대치(`Max`) 클램핑 범위 내에서 회복 및 UI 알림 발행 |
| **전투 스냅샷 조회** | `GetCombatStatSnapshot()` | `FMEOCombatStatSnapshot () const` | • 캐싱된 전투 스냅샷에 최신 `CurrentEnergyShield`를 동기화하여 `FMEODamagePacket`에 주입할 수 있도록 반환 |
| **플랫 피해 조회** | `GetAddedFlatDamagePool()` | `FMEODamagePool () const` | • 장비와 패시브에서 합산된 5대 속성별 플랫 추가 피해(`Stat.Damage.*.Flat`)를 `FMEODamagePool`로 조립해 반환 |
| **상태 알림 이벤트** | `OnHealthChanged` / `OnManaChanged` / `OnEnergyShieldChanged` / `OnActorDied` | Multicast Delegates | • HUD 체력·마나·ES 게이지 갱신 및 사망 시 드랍·퀘스트·맵 진행도 처리를 위한 이벤트 발행 |

---

## 3. 스탯 재계산(`RecalculateAllStats`) 및 무기 세트 스왑 파이프라인

### 장비 스탯 $\rightarrow$ 스킬 분배 및 DPS 산출 인게임 레퍼런스

![장비 스탯 및 보조 젬에서 액티브 스킬로의 스탯 전파 구조](./12124.png)

1. **활성 무기 세트 필터링:**
   * `ActiveWeaponSet == 1`일 때는 `MainHand2`, `OffHand2` 슬롯을 집계에서 제외하고, `ActiveWeaponSet == 2`일 때는 `MainHand1`, `OffHand1` 슬롯을 제외하여 현재 손에 든 무기 세트의 능력치만 정확히 반영합니다.
2. **태그 기반 수치 합산 (`AggregatedTagStats`):**
   * 유효한 장착 아이템의 `Modifiers` 배열을 순회하며 `StatTag`별 `RolledValue`를 `TMap<FName, float>`에 누적합니다.
3. **복리·클램핑 최종 스탯 산출 (`RebuildStatSnapshotFromTagMap`):**
   * **생명력·마나·ES·방어도·회피도:** `(Base + Flat) * (1.0 + Increased)` 공식으로 최대치 및 방어 수치를 산출하며, 현재 자원이 새 최대치를 초과하지 않도록 `FMath::Min`으로 보정합니다.
   * **원소 및 카오스 저항:** `-100% ~ +75% (-1.0f ~ 0.75f)` 상한선으로 클램핑하여 과도한 저항 중첩에 의한 무적 상태를 차단합니다.
4. **클라이언트 복제 및 UI 동기화:**
   * 재계산 완료 후 `OnRep_ResourcePool()`을 호출해 서버(리슨 서버 호스트)와 복제된 클라이언트 양쪽의 HUD 위젯에 변경된 자원 수치를 일괄 브로드캐스트합니다.

---

## 4. 핵심 엔지니어링 및 아키텍처 설계 포인트

* **Zero-Tick 이벤트 구동 스탯 엔진:** 매 프레임 스탯을 다시 계산하지 않고 장비 변경·패시브 투자·무기 스왑 시점에만 `RecalculateAllStats()`를 1회 실행하여 캐싱해 둠으로써 다수의 몬스터와 투사체가 동시에 교전하는 ARPG 환경에서도 CPU 오버헤드를 최소화했습니다.
* **정적 규칙(`UDataTable`)과 동적 인스턴스 데이터의 철저한 분리:** 화폐 크래프팅이나 장비 교체로 수시로 변하는 옵션 수치는 원본 데이터 테이블을 수정하지 않고 `FMEOInventoryItemInstance::Modifiers` 런타임 구조체 배열에서 읽어오도록 설계하여 멀티플레이 복제와 `MEOSaveGameData` 직렬화 일관성을 확보했습니다.
* **Layer 2 연산 엔진과의 무결성 연결:** `GetCombatStatSnapshot()`과 `GetAddedFlatDamagePool()`이 `UMEODamageSubsystem`이 요구하는 입력 구조체(`FMEOCombatStatSnapshot`, `FMEODamagePool`)를 그대로 반환하므로, 스킬 컴포넌트가 별도의 변환 로직 없이 데미지 패킷을 조립할 수 있습니다.

---

## 5. 설계 Q&A 및 검증 노트

* **Q1. 화폐 오브로 개조되는 장비나 런타임에 수치가 변하는 스킬 데이터는 어떻게 관리하나요?**
  * **장비 아이템:** 마스터 데이터 테이블(`UDataTable`)에는 아이템의 기본 베이스 규칙만 정적으로 정의하고, 실제 플레이어가 보유해 오브로 옵션을 바꾸는 개별 아이템은 `FMEOInventoryItemInstance` 구조체의 `Modifiers` 배열을 수정하는 방식으로 동적 상태를 유지합니다.
  * **스킬 데미지:** 스킬 데이터 테이블에는 기본 계수와 태그만 정의하고, 스킬 시전 시점마다 `UMEOStatComponent`에서 최신 `GetCombatStatSnapshot()`과 `GetAddedFlatDamagePool()`을 조회해 `FMEODamagePacket`을 동적으로 조립하므로 장비·버프·환경 변화가 실시간으로 반영됩니다.

* **Q2. 방어도·회피도·ES·마나·정신력의 퍼센트 증가 옵션은 어디서 계산되나요?**
  * **방어도·회피도:** `RebuildStatSnapshotFromTagMap()`에서 `Stat.Armor.Flat/Increased`, `Stat.Evasion.Flat/Increased` 태그를 합산해 복리 공식으로 계산합니다.
  * **생명력·마나·ES·정신력:** 데미지 파이프라인 스냅샷이 아닌 생존·시전 자원 풀(`FMEOResourcePool`) 소속이므로 `RecalculateAllStats()`에서 `Stat.Life.*`, `Stat.Mana.*`, `Stat.EnergyShield.*`, `Stat.Spirit.Flat` 태그를 집계해 `ResourcePool`에 반영합니다.