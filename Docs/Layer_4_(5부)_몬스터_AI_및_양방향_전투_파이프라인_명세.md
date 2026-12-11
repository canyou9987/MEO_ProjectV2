# Layer 4 (5부) 몬스터 AI 및 양방향 전투 파이프라인 명세

## 1. AI 아키텍처 설계 원칙

1. **서버 권한(Server-Authoritative) 의사결정:**
    - `AMEOMonsterAIController::OnPossess()`에서 `HasAuthority()` 검증 후에만 블랙보드 초기화 및 비헤이비어 트리(`BT_Monster`)를 가동하여 클라이언트 변조 및 중복 연산을 차단합니다.
2. **블랙보드 키 단일 원본(SSOT) 관리:**
    - C++(`AMEOMonsterAIController`)에 `static const FName` 상수로 블랙보드 키 이름(`TargetActor`, `TargetLocation`, `IsInAttackRange`)을 정의하여 Service·Task·Decorator 간 문자열 오타를 방지합니다.
3. **데이터 테이블 주도형 공격 분기:**
    - 몬스터 전용 스킬 데이터 테이블(`DT_MonsterActiveSkills`)의 `ProjectileClass` 유무에 따라 원거리 투사체 발사와 근접 전방 원호 타격(`ExecuteMeleeArcHit`)을 단일 파이프라인(`HandleSkillExecuted`)에서 자동 분기합니다.

---

## 2. 클래스 구조도 (Mermaid UML Class Diagram)

```mermaid
classDiagram
    class AMEOMonsterAIController {
        +static const FName BBKey_TargetActor
        +static const FName BBKey_TargetLocation
        +static const FName BBKey_IsInAttackRange
        #TObjectPtr~UBehaviorTree~ BehaviorTreeAsset
        +StopMonsterAI(FString)
        #OnPossess(APawn*)
        #OnUnPossess()
    }

    class UMEOBTService_UpdateTarget {
        #float AttackRangeBuffer
        #TickNode(UBehaviorTreeComponent&, uint8*, float)
    }

    class UMEOBTTask_AttackTarget {
        #ExecuteTask(UBehaviorTreeComponent&, uint8*) EBTNodeResult::Type
    }

    class AMEOMonsterBase {
        #EMEOCharacterFaction Faction
        #EMEOMonseterRarity MonsterRarity
        #float AggroRadius
        #float MeleeAttackRange
        #float MeleeHitRadius
        #FName DefaultSkillRowName
        #TObjectPtr~UDataTable~ ActiveSkillDataTable
        +FindNearestPlayerTarget() AActor*
        +TryAttackCurrentTarget() bool
        +GetAttackRange() float
        #HandleSkillExecuted(...)
        #ExecuteMeleeArcHit(FMEODamagePacket)
    }

    class UMEOSkillComponent {
        +SocketActiveSkill(int32, FName, int32) bool
        +TryActivateSkill(int32, AActor*, FVector) bool
        +OnSkillExecuted
    }

    class AMEOCharacterBase {
        +ReceiveDamagePacket(FMEODamagePacket&) bool
        +IsCharacterDead() bool
        #HandleDeath(AActor*)
    }

    AMEOCharacterBase <|-- AMEOMonsterBase
    AMEOCharacterBase <|-- AMEOPlayerCharacter
    AMEOMonsterAIController --> AMEOMonsterBase : Possess & Control
    AMEOMonsterAIController o-- UMEOBTService_UpdateTarget : BT Service (0.25s 주기)
    AMEOMonsterAIController o-- UMEOBTTask_AttackTarget : BT Task
    UMEOBTService_UpdateTarget --> AMEOMonsterBase : FindNearestPlayerTarget() / GetAttackRange()
    UMEOBTTask_AttackTarget --> AMEOMonsterBase : TryAttackCurrentTarget()
    AMEOMonsterBase *-- UMEOSkillComponent : 0번 슬롯 기본 공격 시전
    AMEOMonsterBase --> AMEOPlayerCharacter : ExecuteMeleeArcHit -> ReceiveDamagePacket()
```

## 3. Behavior Tree 의사결정 및 실행 파이프라인

### ① 비헤이비어 트리 구조 (Flowchart)

```mermaid
flowchart TD
    Root[ROOT / BB_Monster] --> Selector[Selector<br/>Service: MEO Update Target & Range 0.25s]
    Selector --> LeftSeq[Sequence: 공격 브랜치<br/>Decorator: IsInAttackRange Is Set]
    Selector --> RightSeq[Sequence: 추격 브랜치<br/>Decorator: TargetActor Is Set]
    LeftSeq --> AttackTask[Task: MEO Attack Current Target<br/>StopMovement + TryAttackCurrentTarget]
    RightSeq --> MoveTask[Task: Move To TargetActor<br/>NavMesh 경로 추적]
```

### ② 양방향 전투 시퀀스 (Sequence Diagram)

```mermaid
sequenceDiagram
    autonumber
    participant BT as BT_Monster (Service/Task)
    participant AI as AMEOMonsterAIController
    participant Mon as AMEOMonsterBase
    participant Skill as UMEOSkillComponent
    participant Player as AMEOPlayerCharacter
    participant HUD as UMEOMainHUDWidget

    loop 0.25초 주기 (UMEOBTService_UpdateTarget)
        BT->>Mon: FindNearestPlayerTarget()
        Mon-->>BT: NearestPlayer (AggroRadius 1200 이내)
        BT->>BT: Dist2D <= AttackRange + Buffer 판정
        BT->>AI: Blackboard 갱신 (TargetActor, IsInAttackRange)
    end

    alt IsInAttackRange == false (사거리 밖)
        BT->>AI: Move To (TargetActor) 실행
    else IsInAttackRange == true (사거리 진입)
        BT->>AI: StopMovement()
        BT->>Mon: TryAttackCurrentTarget()
        Mon->>Mon: 타겟 방향으로 SetActorRotation()
        Mon->>Skill: TryActivateSkill(0, Player, TargetLoc)
        Skill->>Skill: 쿨타임 검증 & FMEODamagePacket 조립
        Skill-->>Mon: OnSkillExecuted 브로드캐스트
        Mon->>Mon: ExecuteMeleeArcHit() 전방 구체 오버랩 판정
        Mon->>Player: ReceiveDamagePacket(HitPacket)
        Player->>Player: UMEODamageSubsystem 6단계 데미지 정산
        Player-->>HUD: OnHealthChanged 브로드캐스트 (체력바 갱신)
    end
```

## 4. 트러블슈팅 로그 (Troubleshooting)

| **#** | **증상 (Symptom)** | **원인 (Root Cause)** | **해결 방법 (Resolution)** |
| --- | --- | --- | --- |
| **1** | Behavior Tree Service에서 블랙보드 키를 바인딩하는 드롭다운 프로퍼티가 노출되지 않음 | `UMEOBTService_UpdateTarget`가 에디터 키 선택 방식이 아닌 `AMEOMonsterAIController::BBKey_*` C++ 상수로 블랙보드에 직접 기록하는 구조로 설계됨 | `BB_Monster` 에셋의 키 이름을 C++ 상수(`TargetActor`, `TargetLocation`, `IsInAttackRange`)와 대소문자까지 일치시켜 해결 |
| **2** | 몬스터가 플레이어를 추격해 코앞까지 접근하지만 공격을 실행하지 않음 | `BP_MEOMonsterBase`의 `DefaultSkillRowName` 기본값(`Monster_BasicAttack`)에 해당하는 행이 `DT_MonsterActiveSkills` 데이터 테이블에 존재하지 않아 `SocketActiveSkill(0, ...)`이 실패함 | `DT_MonsterActiveSkills`에 `Monster_BasicAttack` 행을 추가하고 `BP_MEOMonsterBase`의 `ActiveSkillDataTable`에 연결하여 해결 |
| **3** | 몬스터가 사거리 진입 즉시 플레이어 체력(`100/100`)을 순식간에 `0`으로 깎아버림 | 데이터 테이블 행 생성 시 `BaseCooldown` 기본값이 `0.0`으로 설정되어 Behavior Tree가 매 프레임 연속으로 `TryActivateSkill()`을 성공시킴 | `DT_MonsterActiveSkills`의 `Monster_BasicAttack` 행에서 `BaseCooldown`을 `1.2`~`1.5`초로 설정하여 정상 공격 주기 확보 |

## 5. 에디터 AI 및 데이터 에셋 구성 요약

- **`BB_Monster`** (`Blackboard`): `TargetActor` (`Object - Actor`), `TargetLocation` (`Vector`), `IsInAttackRange` (`Bool`)
- **`BT_Monster`** (`Behavior Tree`): `Selector` (`UMEOBTService_UpdateTarget` 부착) $\rightarrow$ 좌측 공격 `Sequence` (`IsInAttackRange` 데코레이터 + `UMEOBTTask_AttackTarget`) / 우측 추격 `Sequence` (`TargetActor` 데코레이터 + `Move To`)
- **`BP_MEOMonsterAIController`** (부모: `AMEOMonsterAIController`): `BehaviorTreeAsset = BT_Monster` 할당
- **`DT_MonsterActiveSkills`** (`FMEOActiveSkillTableRow`): `Monster_BasicAttack` 행 등록 (`ProjectileClass = None`, `BaseSpellDamage.Physical = 15.0`, `BaseCooldown = 1.2`)
- **`BP_MEOMonsterBase`** (부모: `AMEOMonsterBase`): `AIControllerClass = BP_MEOMonsterAIController`, `AutoPossessAI = Placed in World or Spawned`, `ActiveSkillDataTable = DT_MonsterActiveSkills`, `LootDropTable = DT_LootDrop` 할당
- **`TestMap`**: `NavMeshBoundsVolume` 배치로 AI 경로 탐색 영역 활성화