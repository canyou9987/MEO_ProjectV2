# 에디터 통합 및 트러블슈팅 기록 (2부): 데이터 테이블 스킬 시전 및 투사체·풀링 파이프라인 2026/12/09

## 1. 진행 요약 (4단계 완료)

- **마스터 스킬 데이터 테이블 구축:** `FMEOActiveSkillTableRow` 기반 `DT_ActiveSkills` 생성 및 `Skill_Fireball` 행 등록
- **투사체 블루프린트 및 풀링 연동:** `AMEOProjectileBase` 상속 `BP_MEOProjectile_Fireball` 구성 및 `UMEOPoolingSubsystem` 대여·반납 사이클 검증
- **스킬 시전 파이프라인 검증:** 좌클릭(`IA_Skill_0`) $\rightarrow$ `Server_RequestSkillCast` $\rightarrow$ `UMEOSkillComponent`(자원·쿨타임 검증) $\rightarrow$ 투사체 직선 발사 루프 동작 확인

---

## 2. 핵심 트러블슈팅 (Troubleshooting)

### Issue 1. C++와 블루프린트 간 `BeginPlay` 실행 순서 역전으로 인한 초기 스킬 장착 실패

- **증상 (Symptom):**
    - `BP_MEOPlayerCharacter`의 `Class Defaults`에 `DT_ActiveSkills`를 할당하고 `Event BeginPlay`에서 `SocketActiveSkill(0, "Skill_Fireball")`을 호출했으나, 런타임에 0번 슬롯 스킬 장착이 `false`를 반환하며 발사되지 않음.
- **원인 분석 (Root Cause):**
    - 언리얼 엔진의 생명주기 규칙상 C++ `AMEOPlayerCharacter::BeginPlay()` 내부에서 `Super::BeginPlay()`가 호출되는 즉시 **블루프린트 `Event BeginPlay`가 먼저 실행**됨.
    - 기존 코드는 `Super::BeginPlay()` 이후에 `SkillComponent->SetSkillDataTables()`를 호출하고 있었기 때문에, 블루프린트가 `SocketActiveSkill`을 호출하는 순간에는 `ActiveSkillDataTable == nullptr` 상태여서 데이터 조회가 실패함.
- **해결 방안 (Resolution):**
    
    ![image.png](codeview12.png)
    
    - `AMEOPlayerCharacter::BeginPlay()`에서 `InventoryComponent`, `PassiveTreeComponent`, `SkillComponent`에 마스터 데이터 테이블을 주입하는 로직을 **`Super::BeginPlay()` 호출 이전**으로 배치하여, 블루프린트 `BeginPlay` 진입 시점에 데이터 테이블 참조가 이미 유효하도록 보장.

---

### Issue 2. 바닥(`Floor`) 액터 타겟팅 및 무조건적 유도(`Homing`) 활성화로 인한 `(0, 0, 0)` 비행 현상

- **증상 (Symptom):**
    - 마우스 좌클릭으로 스킬을 발사하면 투사체가 커서 방향으로 직선 비행하지 않고, 맵 정중앙 `(0, 0, 0)` 좌표로 휘어져 날아간 뒤 그 자리에 멈춰 섬.
        

https://github.com/user-attachments/assets/7e3193d9-2c8e-47ea-b975-c79ead2f54b1


        
- **원인 분석 (Root Cause):**
    - `AMEOPlayerController::HandleSkillSlotInput()`에서 `GetActorUnderCursor()`로 커서 아래 액터를 조회할 때, 몬스터가 없는 지면을 클릭하면 월드 바닥 액터(`Floor`, `StaticMeshActor`)가 반환되어 `TargetActor`로 전달됨.
    - `AMEOProjectileBase::ActivateProjectile()`가 스킬의 유도 속성 여부와 무관하게 `IsValid(InHomingTarget)` 조건만으로 `bIsHomingProjectile = true`를 활성화하여, 모든 투사체가 `Floor` 액터의 피벗 위치인 `(0, 0, 0)`을 향해 유도 미사일처럼 비행함.
- **해결 방안 (Resolution):**
    
  

https://github.com/user-attachments/assets/4d76a850-8cfb-40a3-8b74-89080d039b5b


    
    - **전투 대상 타겟 필터링:** `HandleSkillSlotInput()`에서 커서 아래 액터를 `Cast<AMEOCharacterBase>(HoveredActor)`로 필터링하여, 배경이나 바닥 메시는 `TargetActor`로 전달되지 않도록 차단.
    - **태그 기반 유도 제어(`Skill.Homing`):** `ActivateProjectile()`에서 `CachedDamagePacket.DamageTags`에 `Skill.Homing` 태그가 포함된 경우에만 유도(`bIsHomingProjectile`)를 활성화하고, 일반 투사체는 커서 방향 2D 벡터로 직선 비행하도록 개선.

---

### Issue 3. `WorldStatic` 충돌(`Block`) 시 풀 반납 이벤트 누락

- **증상 (Symptom):**
    - 투사체가 벽이나 바닥(`ECC_WorldStatic`)에 부딪혀 정지한 뒤에도 즉시 풀로 반납되지 않고 최대 수명(`3.0초`)이 만료될 때까지 충돌 지점에 떠 있음.
- **원인 분석 (Root Cause):**
    - `CollisionSphere`는 `ECC_Pawn`에 대해 `ECR_Overlap`, `ECC_WorldStatic`에 대해 `ECR_Block`으로 설정되어 있으나, 이벤트 바인딩은 `OnComponentBeginOverlap`만 연결되어 있어 `Block` 충돌 시 콜백이 호출되지 않음.
- **해결 방안 (Resolution):**
    - `AMEOProjectileBase`에 `HandleSphereHit()` 함수를 구현하여 `CollisionSphere->OnComponentHit`에 바인딩하고, 벽·지형 충돌 시 광역 폭발(`TriggerAoEExplosion`) 처리 후 즉시 `DeactiveAndReturnToPool()`을 호출하도록 수정.

---

## 3. 향후 통합 로드맵 (5~6단계)

- **5단계 (몬스터 전투 & 피격 검증):** `BP_MEOMonsterBase` 배치 후 투사체 피격, `UMEODamageSubsystem` 6단계 데미지 정산 및 사망 처리(`HandleDeath`) 검증
- **6단계 (전리품 산개 스폰 & 루팅 코어 루프):** 몬스터 처치 시 `BP_MEOLootItemActor` 스폰 및 `F`키(`IA_Interact`) 인벤토리 획득 루프 검증
