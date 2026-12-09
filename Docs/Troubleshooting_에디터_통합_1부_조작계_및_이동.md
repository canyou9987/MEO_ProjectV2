# 에디터 통합 및 트러블슈팅 기록 (1부): Enhanced Input 전환과 독립 카메라 조작계 2026/12/09

## 1. 진행 요약 (1~3단계 완료)

- **1단계 (세션 & 게임모드):** `AMEOGameMode` 상속 `BP_MEOGameMode` 구성 및 `Project Settings` 기본 게임모드·게임인스턴스 바인딩 완료
- **2단계 (Enhanced Input & 카메라):** 레거시 `InputComponent` 바인딩을 UE5 `Enhanced Input`(`IA_*`, `IMC_MEODefault`) 아키텍처로 마이그레이션하고 `AMEOCameraPawn` 쿼터뷰 줌 제어 검증 완료
- **3단계 (플레이어 캐릭터 & 트윈스틱 조작):** `BP_MEOPlayerCharacter` 스폰 파이프라인 연동 및 **WASD 8방향 이동 + 마우스 커서 조준 회전 + WASD 기준 구르기** 구현 완료

---

## 2. 핵심 트러블슈팅 (Troubleshooting)

### Issue 1. 독립 카메라(`CameraPawn`) 구조에서 플레이어 캐릭터 이동·구르기 무반응 현상

- **증상 (Symptom):**
    - `AMEOGameMode`에서 `BP_MEOPlayerCharacter`가 정상 스폰되고 카메라는 캐릭터를 추종하지만, WASD 입력 시 캐릭터가 제자리에서 방향만 미세하게 회전할 뿐 실제 위치 이동(`AddMovementInput`)과 구르기(`LaunchCharacter`)가 전혀 작동하지 않음.
- **원인 분석 (Root Cause):**
    - 캐릭터 사망 시에도 시점과 UI가 파괴되지 않도록 `AMEOPlayerController`가 전투 캐릭터가 아닌 독립 카메라 폰(`AMEOCameraPawn`)을 `Possess`하는 구조를 채택함
    - 이로 인해 `AMEOPlayerCharacter`는 `Controller == nullptr` 상태가 되는데, 언리얼 엔진의 `UCharacterMovementComponent`는 기본적으로 **컨트롤러가 빙의되지 않은 캐릭터의 이동 물리 연산을 건너뛰는 최적화(`bRunPhysicsWithNoController = false`)**가 활성화되어 있음.
- **해결 방안 (Resolution):**
    - `AMEOPlayerCharacter` 생성자에서 `GetCharacterMovement()->bRunPhysicsWithNoController = true;`를 명시적으로 활성화하여, 컨트롤러가 `AMEOCameraPawn`을 소유한 상태에서도 전투 캐릭터의 이동 입력 누적 및 `LaunchCharacter` 물리 연산이 정상 수행되도록 해결.
    
    ```jsx
    AMEOPlayerCharacter::AMEOPlayerCharacter()
    {
        .......
        if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
        {
            //  독립 카메라(CameraPawn) 구조로 인해 PlayerController가 직접 Possess 하지 않더라도
            //  이동 입력(AddMovementInput) 및 구르기(LaunchCharacter) 물리 연산이 정상 실행되도록 허용
            MoveComp->bRunPhysicsWithNoController = true;
            MoveComp->bOrientRotationToMovement = false;
            MoveComp->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
            MoveComp->MaxWalkSpeed = 600.0f;
        }
    }
    ```
    

---

### Issue 2. `UInputMappingContext` 등록 시점 오류 및 줌 축 반전

- **증상 (Symptom):**
    - `AMEOPlayerController` 생성자에서 `UEnhancedInputLocalPlayerSubsystem::AddMappingContext()`를 호출했으나 런타임에 입력 매핑이 전혀 등록되지 않음. 또한 마우스 휠을 위로 굴릴 때 줌 인이 아닌 줌 아웃으로 동작함.
- **원인 분석 (Root Cause):**
    - C++ 생성자 호출 시점에는 아직 `PlayerController`에 `ULocalPlayer` 인스턴스가 바인딩되기 전이므로 `GetLocalPlayer()`가 `nullptr`을 반환하며, 블루프린트 디테일 패널에 할당된 `DefaultMappingContext` 프로퍼티 또한 생성자 실행 이후에 직렬화 로드됨.
    - `AMEOCameraPawn::AdjustZoom()`은 입력 축 값을 `TargetArmLength`에 가산하는 방식이므로 양수(`+1`) 입력 시 카메라 거리가 멀어짐.
- **해결 방안 (Resolution):**
    - IMC 등록 로직을 `AMEOPlayerController::BeginPlay()`의 `if (IsLocalController())` 블록 내부로 이동하여 로컬 플레이어 서브시스템 초기화 보장.
    - C++ 코드를 수정하지 않고 `IMC_MEODefault` 데이터 에셋의 `IA_Zoom` 매핑에 `Negate` 모디파이어를 추가하여 데이터 주도 방식으로 줌 방향 반전 처리.

---

### Issue 3. 쿼터뷰 트윈스틱 조작감 개선 (커서 조준과 WASD 구르기 방향 분리)

- **증상 (Symptom):**
    - 초기 구현에서는 `bOrientRotationToMovement = true`로 인해 이동 중 스킬을 쓰면 캐릭터가 이동 방향과 커서 방향 사이에서 1프레임 만에 급격히 회전하고, 구르기(`Space Bar`) 역시 이동 키와 무관하게 마우스 커서 방향으로만 발동됨.
    - 또한 `Input_Move()`에서 입력 벡터를 지역 변수(`MoveAxis`)로만 받아 멤버 변수 `CurrentMoveAxis`가 갱신되지 않는 버그 확인.
- **해결 방안 (Resolution):**
    - **커서 조준 상시 보간:** `bOrientRotationToMovement`를 `false`로 전환하고, `AMEOPlayerController::PlayerTick()`에서 사망·구르기 상태가 아닐 때 마우스 커서 월드 좌표를 향해 `FMath::RInterpTo()`로 부드럽게 회전하도록 개선.
    - **WASD 8방향 구르기 분리:** `IA_Move`의 `Triggered`, `Completed`, `Canceled` 이벤트를 모두 바인딩하여 멤버 변수 `CurrentMoveAxis`를 실시간 추적하고, `RequestDodgeRoll()` 호출 시 이동 키가 눌려 있으면 카메라 Yaw 기준 WASD 8방향으로, 정지 상태일 때는 캐릭터 정면 방향으로 구르도록 분기.

---

## 3. 향후 통합 로드맵 (4~6단계)

- **4단계 (마스터 데이터 테이블 구축):** `DT_ActiveSkills`, `DT_ItemBase`, `DT_Affixes` 에셋 생성 및 컴포넌트 주입
- **5단계 (스킬 및 오브젝트 풀링 검증):** 좌클릭(`IA_Skill_0`) 입력을 통한 투사체(`AMEOProjectileBase`) 발사 및 `UMEOPoolingSubsystem` 대여·반납 사이클 검증
- **6단계 (몬스터 전투 & 루팅 코어 루프):** `BP_MEOMonsterBase` 피격 데미지 연산, 사망 시 `BP_MEOLootItemActor` 산개 스폰 및 `F`키(`IA_Interact`) 루팅 검증