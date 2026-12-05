# 제목 없음

# Layer 4 (1부): 공통 전투 캐릭터 베이스 명세

## 1. 개요 (Overview)

- **클래스명:** `AMEOCharacterBase` (`ACharacter` 상속, `UCLASS(Abstract)`)
- **파생 클래스:** `AMEOPlayerCharacter` (플레이어), `AMEOMonsterCharacter` (몬스터)
- **핵심 역할:**
    - 플레이어와 몬스터가 공통으로 사용하는 핵심 전투 컴포넌트(`UMEOStatComponent`, `UMEOSkillComponent`) 내장 및 초기화
    - 투사체·근접 타격·장판·DoT 등 월드 내 모든 공격 판정이 단일 경로로 수렴하는 **중앙 피격 정산 파이프라인(`ReceiveDamagePacket`)** 제공
    - 상태이상(`UMEOAilmentSubsystem`) 및 시간/행동 속도(`UMEOTimeSubsystem`)와 연동된 **동결(Freeze) 하드 CC 이동 정지 및 가·감속 동기화**
    - 중복 사망 처리 방지(`bIsDeadHandled`) 및 사망 시 이동·충돌 비활성화(`HandleDeath`)

---

## 2. 아키텍처 설계 및 공용화 근거

- **전투 파이프라인 단일화:** 플레이어가 몬스터를 타격할 때와 몬스터가 플레이어를 타격할 때 별도의 피해 계산 로직을 두지 않고 `ReceiveDamagePacket(FMEODamagePacket&)` 한 곳으로 통일하여 유지보수성과 데이터 일관성을 확보했습니다.
- **Zero-Tick 컴포넌트 공용화:** `UMEOStatComponent`와 `UMEOSkillComponent`는 `bCanEverTick = false` 기반 이벤트 구동 컴포넌트이므로 일반 몬스터에게 부착해도 틱 부하가 발생하지 않으며, 희귀(Rare) 몬스터의 접사 스탯 스케일링 및 보스 몬스터의 다중 패턴 스킬 시전에 플레이어와 동일한 연산 구조를 재사용할 수 있습니다.

---

## 3. 프로퍼티 및 델리게이트 명세 (`MEOCharacterBase.h`)

### 3.1 내장 컴포넌트 및 주요 프로퍼티

| 멤버명 | 타입 | 설명 |
| --- | --- | --- |
| `StatComponent` | `TObjectPtr<UMEOStatComponent>` | 공격·방어 스냅샷, 저항력, 생명력·마나·ES 런타임 풀 관리 |
| `SkillComponent` | `TObjectPtr<UMEOSkillComponent>` | 액티브 스킬 슬롯, 쿨타임·자원 소모 검증 및 데미지 패킷 조립 |
| `BaseMoveSpeed` | `float` | 행동 속도 배율(`1.0f`) 기준 기본 이동 속도 (기본값 `600.0f`) |
| `bIsDeadHandled` | `bool` | 동일 프레임 다중 피격 시 사망 처리(`HandleDeath`) 중복 호출 방지 플래그 |

### 3.2 이벤트 델리게이트

| 델리게이트명 | 시그니처 | 용도 |
| --- | --- | --- |
| `OnCharacterDamaged` | `FOnMEOCharacterDamaged(AActor* InstigatorActor, const FMEODamagePacket& FinalDamagePacket)` | 피격 시 플로팅 데미지 텍스트 출력, 피격 히트 리액션 및 사운드 연출 트리거 |
| `OnCharacterDied` | `FOnMEOCharacterDied(AActor* DeadActor, AActor* KillerActor)` | 몬스터 사망 시 루트 드랍·맵/퀘스트 진행도 갱신, 플레이어 사망 시 리스폰 UI 트리거 |

---

## 4. 중앙 피격 정산 파이프라인 (`ReceiveDamagePacket`)

모든 피격 판정은 서버 권한(`HasAuthority()`)에서 아래 **6단계 순차 파이프라인**을 관통합니다.

1. **방어자 스냅샷 주입:** `StatComponent->GetCombatStatSnapshot()`을 조회해 피격자 본인의 최신 방어도(`Armor`), 회피율(`EvasionRating`), 속성 저항(`Resitances`), 잔여 에너지 보호막(`CurrentEnergyShield`)을 `InOutDamagePacket`에 채웁니다.
2. **6단계 데미지 연산 (`UMEODamageSubsystem::CalculateDamage`):** 속성 전환, 합/곱연산 증폭, 명중/회피 판정, 치명타 배율, 방어도·저항 감쇄, ES/생명력 피해 배분을 일괄 수행합니다. (`bIsEvaded == true`일 경우 `0` 데미지로 즉시 종료)
3. **상태이상 피해 증폭 반영 및 자원 차감:** `UMEOAilmentSubsystem::GetShockDamageTakenMultiplier(this)`로 감전(Shock) 등 받는 피해 증가 배율을 곱한 뒤 `StatComponent->ApplyMitigatedDamage()`로 ES와 생명력을 차감합니다.
4. **상태이상 유발 판정 (`UMEOAilmentSubsystem::EvaluateAndApplyAilments`):** 피격자의 최대 생명력을 상태이상 한계치(`TargetAilmentThreshold`)로 삼고 공격자의 상태이상 보너스 스탯을 반영해 점화·동결·감전·중독을 판정합니다.
5. **전투 트리거 이벤트 전파 (`UMEOTriggerSubsystem::NotifyCombatEvent`):**
    - 최종 피해량이 `0`보다 크면 피격자 기준으로 `EMEOTriggerCondition::OnDamageTaken`(피격 시 시전, CWDT) 이벤트를 통지합니다.
    - 치명타 적중(`bIsCriticalHit == true`)이면 공격자 기준으로 `EMEOTriggerCondition::OnCriticalHit`(치명타 시 시전, CoC) 이벤트를 통지합니다.
6. **사망 및 처치 트리거 처리 (`HandleDeath`):** `StatComponent->isDead()` 도달 시 공격자 기준으로 `EMEOTriggerCondition::OnKill`(처치 시 시전) 이벤트를 전파한 뒤 이동 컴포넌트 비활성화, 캡슐 콜리전 해제 및 `OnCharacterDied`를 브로드캐스트합니다.

---

## 5. 구현 상세 Q&A (`MEOCharacterBase.cpp`)

### Q1. `HandleAilmentStateChanged`에서 `OnAilmentInflicted`(상태이상 유발 시 시전) 트리거를 호출하지 않고 동결 속도 갱신만 남긴 이유는 무엇인가요?

```cpp
void AMEOCharacterBase::HandleAilmentStateChanged(AActor* TargetActor, EMEOAilmentType AilmentType, bool bApplied)
{
    if (TargetActor != this)
    {
        return;
    }

    // 동결(Freeze) 부여·해제 시 즉시 이동 속도를 0 또는 정상 배율로 갱신
    if (AilmentType == EMEOAilmentType::Freeze)
    {
        RefreshMovementSpeedFromActionSpeed();
    }
}
```

```jsx
    //  상태이상 신규 유발 시 공격자의 Cast on Freeze/Shock/Ignite 트리거 통지 <- 폐기
    if (bApplied && HasAuthority())
    {
        if (UWorld* World = GetWorld())
        {
            if (UMEOTriggerSubsystem* TriggerSub = World->GetSubsystem<UMEOTriggerSubsystem>())
            {
                FMEOTriggerEventContext AilmentCtx;
                AilmentCtx.Condition = EMEOTriggerCondition::OnAilmentInflicted;
                AilmentCtx.SourceActor = this;
                AilmentCtx.TargetActor = this;  //  <- 목표물도 this라고 왜? TargetActor 아니야?이건 적용 대상 아니야? 위가 발생 시킨 원인이고?
                AilmentCtx.EventLocation = GetActorLocation();
                TriggerSub->NotifyCombatEvent(AilmentCtx);
            }
        }
    }
```

- `OnAilmentStateChanged` 델리게이트는 `(TargetActor, AilmentType, bApplied)` 3개 인자만 전달하므로 상태이상을 유발한 **공격자(`InstigatorActor`) 참조를 포함하지 않습니다**.
- 만약 피격자(`this`) 내부에서 `SourceActor = this`로 트리거 이벤트를 발송하면, 몬스터가 동결에 걸렸을 때 몬스터 자신의 트리거가 발동하는 주체 역전 버그가 발생합니다. 따라서 피격자 측 콜백에서는 동결(`Freeze`) 부여·해제에 따른 이동 속도 정지/복구만 수행하고, `OnAilmentInflicted` 트리거 통지는 `InstigatorActor` 정보를 직접 보유한 `UMEOAilmentSubsystem::ApplyAilmentInstance` 계층에서 처리하도록 책임을 분리했습니다.

---

### Q2. `HandleSkillExecuted`의 기본 구현이 즉시 타격 처리만 수행하는 이유와 애니메이션·투사체 연동 구조는 어떻게 되나요?

- `AMEOCharacterBase`는 월드 배치 형태나 메쉬·몽타주 에셋을 알지 못하는 추상 베이스(`UCLASS(Abstract)`)이므로, 타겟 액터가 지정된 단일 즉시 타격의 기본 동작만 정의해 두었습니다.
- 실제 투사체 발사, 범위 장판 생성, 근접 무기 궤적 판정은 하위 클래스(`AMEOPlayerCharacter`, `AMEOMonsterCharacter`)에서 `HandleSkillExecuted()`를 오버라이드하여 **스킬 몽타주 재생(행동 속도 `GetEffectiveActionSpeed` 반영) $\rightarrow$ 타격 프레임 `AnimNotify` 발동 $\rightarrow$ 투사체 스폰 또는 오버랩 판정 실행** 순서로 확장합니다.