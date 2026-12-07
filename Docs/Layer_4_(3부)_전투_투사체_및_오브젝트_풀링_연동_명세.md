# Layer 4 (3부): 전투 투사체 및 오브젝트 풀링 연동 명세

## 1. 개요 (Overview)

* **핵심 클래스:** `AMEOProjectileBase` (`AActor` 상속), `UMEOPoolingSubsystem` (`UWorldSubsystem` 상속)
* **연동 클래스:** `AMEOPlayerCharacter`, `AMEOCharacterBase`, `FMEOActiveSkillTableRow` (`DT_ActiveSkills`)
* **핵심 역할:**
  * 핵앤슬래시 특유의 다수 투사체 스폰·소멸 환경에서 발생하는 런타임 `SpawnActor`/`Destroy` 오버헤드 및 GC(가비지 컬렉션) 스파이크를 차단하기 위한 **오브젝트 풀링 기반 투사체 수명주기** 구축
  * 풀 재사용 시 이전 발사의 피해 패킷, 유도 타겟, 관통 히트 목록이 잔류하지 않도록 상태를 완전히 초기화하는 **`ActivateProjectile` / `DeactiveAndReturnToPool`** 파이프라인 설계
  * 직격(Single Hit), 유도(Homing), 다중 관통(Pierce), 광역 폭발(AoE Sweep) 판정을 데이터 테이블(`FMEOActiveSkillTableRow`) 파라미터만으로 제어하는 데이터 주도형 구조 확립

---

## 2. 아키텍처 및 데이터 흐름

```
[AMEOPlayerCharacter::HandleSkillExecuted]
       │  1. DT_ActiveSkills 조회 (ProjectileClass, Speed, Pierce, ExplosionRadius, LifeSpan)
       ▼
[UMEOPoolingSubsystem::AcquireFromPool]
       │  2. O(1) Pop()으로 비활성 투사체 대여 (부족 시 예외 스폰) & 렌더링/충돌 활성화
       ▼
[AMEOProjectileBase::ActivateProjectile]
       │  3. FMEODamagePacket 복사본 주입, 속도/유도/수명 타이머 가동
       ▼
[HandleSphereBeginOverlap (Server Authority)]
       ├── 적(AMEOCharacterBase) 충돌
       │     ├─ AlreadyHitActors 중복 피격 필터링
       │     ├─ 패킷 복사본(HitPacket) 생성 → TargetChar->ReceiveDamagePacket()
       │     ├─ ExplosionRadius > 0 이면 TriggerAoEExplosion() 범위 피격
       │     └─ RemainingPierceCount > 0 이면 차감 후 계속 비행 / 0이면 풀 반납
       └── 지형(WorldStatic) 충돌 또는 LifeSpan 만료
             ├─ ExplosionRadius > 0 이면 TriggerAoEExplosion() 범위 피격
             └─ DeactiveAndReturnToPool() → UMEOPoolingSubsystem::ReturnToPool()
```

---

## 3. 프로퍼티 및 주요 API 명세

### 3.1 `UMEOPoolingSubsystem` (`MEOPoolingSubsystem.h`)

| 메서드명 | 역할 | 핵심 최적화 기법 |
| :--- | :--- | :--- |
| `PrewarmPool` | 로딩/시작 시 지정 클래스 액터를 미리 생성해 비활성 대기열에 적재 | `Hidden`, `NoCollision`, `TickDisabled` 상태로 CPU/렌더 부하 제거 |
| `AcquireFromPool` | 풀에서 즉시 사용 가능한 액터 대여 | `TArray::Pop()` 기반 $O(1)$ 상수 시간 추출 |
| `ReturnToPool` | 소멸된 투사체를 파괴하지 않고 상태 리셋 후 풀에 반환 | `MaxPoolSize`(기본 200) 초과 시 `Destroy()`로 메모리 누수 방지 |

### 3.2 `AMEOProjectileBase` (`MEOProjectileBase.h`)

| 멤버 / 메서드명 | 타입 | 설명 |
| :--- | :--- | :--- |
| `CollisionSphere` | `TObjectPtr<USphereComponent>` | 지형(`WorldStatic` Block) 및 캐릭터(`Pawn` Overlap) 감지 구체 |
| `ProjectileMovement` | `TObjectPtr<UProjectileMovementComponent>` | 직선 비행 및 유도(`bIsHomingProjectile`) 이동 제어 (`bAutoActivate = false`) |
| `CachedDamagePacket` | `FMEODamagePacket` | 발사 시점 공격자 스탯과 스킬 배율이 조립된 원본 데미지 패킷 |
| `RemainingPierceCount` | `int32` | 남은 적 관통 횟수 (0 도달 시 충돌 즉시 풀 반납) |
| `ExplosionRadius` | `float` | 착탄 시 범위 폭발 반경 (0.0f이면 단일 직격 투사체로 동작) |
| `ActivateProjectile` | `void` | 위치·방향·데미지 패킷·유도 타겟·관통·폭발·생존 타이머 일괄 초기화 및 발사 |
| `DeactiveAndReturnToPool` | `void` | 타이머·충돌·이동 컴포넌트 비활성화 후 `UMEOPoolingSubsystem::ReturnToPool()` 호출 |
| `TriggerAoEExplosion` | `void` | `OverlapMultiByChannel` 구체 스윕으로 폭발 반경 내 적 일괄 피격 정산 |

### 3.3 `FMEOActiveSkillTableRow` 투사체 확장 필드 (`MEOCombatTypes.h`)

| 필드명 | 타입 | 기본값 | 설명 |
| :--- | :--- | :--- | :--- |
| `ProjectileClass` | `TSubclassOf<AActor>` | `nullptr` | 풀에서 대여할 투사체 액터/블루프린트 클래스 |
| `ProjectileSpeed` | `float` | `1800.0f` | 투사체 초기 및 최대 비행 속도 (`cm/s`) |
| `BasePierceCount` | `int32` | `0` | 기본 관통 가능 적 수 |
| `ExplosionRadius` | `float` | `0.0f` | 착탄 폭발 반경 (`cm`) |
| `ProjectileLifeSpan` | `float` | `3.0f` | 미착탄 시 자동 풀 반납까지의 최대 생존 시간(초) |

---

## 4. 구현 상세 Q&A (`MEOProjectileBase.cpp`)

### Q1. 관통 투사체와 폭발 투사체에서 `CachedDamagePacket`을 직접 넘기지 않고 복사본(`HitPacket` / `AoEPacket`)을 만들어 전달하는 이유는 무엇인가요?
* `AMEOCharacterBase::ReceiveDamagePacket(FMEODamagePacket& InOutDamagePacket)`는 연산 과정에서 방어자의 방어도·저항력·회피·치명타 결과를 패킷 내부 필드(`TargerActor`, `MitigatedDamage`, `TotalFinalDamage`, `bIsEvaded`)에 직접 덮어씁니다.
* 만약 원본 `CachedDamagePacket`을 그대로 전달하면, 첫 번째 적에게 빗나가(`bIsEvaded = true`)거나 방어력이 높은 적에게 감쇄된 수치가 **뒤이어 관통당하는 두 번째 적이나 광역 폭발 대상에게까지 오염되어 전달**됩니다.
* 이를 방지하기 위해 피격 대상마다 로컬 복사본을 생성해 원본 공격 패킷의 불변성(Immutability)을 보장했습니다.

### Q2. `AMEOProjectileBase`를 추상 클래스(`Abstract`)로 만들지 않고 일반 클래스로 설계한 이유는 무엇인가요?
* 일반 석궁 볼트, 파이어볼, 유도탄, 폭발 화살처럼 직선·유도·관통·범위 폭발 조합으로 동작하는 투사체는 별도의 C++ 파생 클래스를 작성하지 않고도 **블루프린트 자식 클래스(메쉬·나이아가라 이펙트만 교체)와 데이터 테이블 수치 조합만으로 즉시 운용**할 수 있습니다.
* 반면 지면 바운스 후 지연 기폭되는 유탄(`GrenadeProjectile`)이나 지형 반사 투사체처럼 고유 물리 로직이 필요한 경우에만 `AMEOProjectileBase`를 상속받아 확장하도록 설계했습니다.

### Q3. 투사체 충돌 판정을 서버(`HasAuthority()`)에서만 활성화하는 이유는 무엇인가요?
* 클라이언트에서 충돌 오버랩을 동시에 실행할 경우 네트워크 지연으로 인해 클라이언트 화면에서는 맞았지만 서버에서는 빗나가는 판정 불일치나 중복 데미지 이벤트가 발생할 수 있습니다.
* 따라서 서버 권한에서만 `CollisionSphere`의 오버랩 판정 및 수명 타이머를 가동하고, 클라이언트는 액터 위치 복제(`SetReplicateMovement(true)`)를 통해 시각적 비행 연출만 담당하도록 책임을 분리했습니다.
```

---

### `README.md` 추가 스니펫

`README.md`의 **1. 시스템 아키텍처 및 기술 명세 (Docs)** 및 **2. C++ 소스 코드 구조** 섹션에 아래 내용을 추가해 주시면 됩니다:

```markdown
* **[Layer 4 (3부): 전투 투사체 및 오브젝트 풀링 연동 명세](./Docs/Layer_4_(3부)_전투_투사체_및_오브젝트_풀링_연동_명세.md)**
  * `AMEOProjectileBase` & `UMEOPoolingSubsystem`: 풀 재사용 초기화(`ActivateProjectile`/`DeactiveAndReturnToPool`), 관통·유도·광역 폭발(`TriggerAoEExplosion`) 판정 및 `DT_ActiveSkills` 데이터 주도 스폰 연동
```

```markdown
* **`Combat/`**
  * `AMEOProjectileBase`: 오브젝트 풀링 기반 직격·관통·유도·광역 폭발 전투 투사체 액터 (`AActor`)
```

명세서 정리 후 바로 다음 단계인 **Layer 4 (4부): 몬스터 캐릭터 베이스(`AMEOMonsterBase`) 및 진영(Faction)·AI 전투 계층**으로 넘어갈까요?