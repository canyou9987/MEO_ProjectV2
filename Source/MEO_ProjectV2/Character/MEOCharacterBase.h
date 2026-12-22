// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MEO_ProjectV2/DataStruct/MEOCombatTypes.h"
#include "MEOCharacterBase.generated.h"

class UMEOStatComponent;
class UMEOSkillComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOCharacterDamaged, AActor*, InstigatorActor, const FMEODamagePacket&,FinalDamagePacket);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOCharacterDied, AActor*, DeadActor, AActor*, KillerActor);

UCLASS(Abstract)
class MEO_PROJECTV2_API AMEOCharacterBase : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AMEOCharacterBase();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:	
	//---------------------------------------------------
    //  [중앙 전투 피격 정산 및 사망 처리 파이프라인]
    //---------------------------------------------------

    //  모든 공격(투사체/근접/범위/트리거)의 단일 피격 진입점 (서버 권한 실행)
    UFUNCTION(BlueprintCallable, Category = "MEO|Combat")
    virtual bool ReceiveDamagePacket(UPARAM(ref) FMEODamagePacket& InOutDamagePacket);

    UFUNCTION(BlueprintCallable, Category = "MEO|Combat")
    void NotifyMonsterHitToController(FMEODamagePacket& InOutDamagePacket);
    //  현재 캐릭터 사망 상태인지 확인
    UFUNCTION(BlueprintPure, Category = "MEO|Combat")
    bool IsCharacterDead() const;

    //  현재 행동 속도 배율(동결/냉각/가속 반영)에 맞춰 이동 속도 갱신
    UFUNCTION(BlueprintCallable, Category = "MEO|Movement")
    virtual void RefreshMovementSpeedFromActionSpeed();

    //---------------------------------------------------
    //  [컴포넌트 및 전투 스냅샷]
    //---------------------------------------------------

    //  컴포넌트 Getter
    UFUNCTION(BlueprintPure, Category = "MEO|Components")
    UMEOStatComponent* GetStatComponent() const { return StatComponent; }

    UFUNCTION(BlueprintPure, Category = "MEO|Components")
    UMEOSkillComponent* GetSkillComponent() const { return SkillComponent; }

    //  UI 플로팅 데미지 텍스트 및 피격 연출 연동 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOCharacterDamaged OnCharacterDamaged;

    //  사망 처리(몬스터 드랍/퀘스트 카운트/플레이어 리스폰 UI)연동 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOCharacterDied OnCharacterDied;

protected:
    //  UMEOSkillComponent::OnSkillExcuted 수신 콜백 (하위 클래스 에서 투사체/근접 판정 오버라이드)
    UFUNCTION()
    virtual void HandleSkillExecuted(
        int32 SkillSlotIndex,
        FName ActiveSkillRowName,
        const FMEODamagePacket& PreparedDamagePacket,
        AActor* TargetActor,
        FVector TargetLocation
    );

    // UMEOAilmentSubsystem::OnAilmentStateChanged 수신 콜백 (동결 CC 속도 정지 및 트리거 연동)
    UFUNCTION()
    void HandleAilmentStateChanged(AActor* TargetActor, EMEOAilmentType AilmentType, bool bApplied);

    //  생명력 0 도달 시 사망 처리 진입점 (레그돌/콜리전 비활성화/델리게이트 방송)
    virtual void HandleDeath(AActor* KillerActor);

    //---------------------------------------------------
    //  [공통 내장 컴포넌트]
    //---------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UMEOStatComponent> StatComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UMEOSkillComponent> SkillComponent;
    
    //  SkillComponent와 StatComponent도 몬스터들도 같이 들어가야한다고???
    //  음....그래야할지도??? 모디파이어 적용이나,스텟 관리측면에서 봤을때는 필요할지도? 어차피 ZeroTick이고??
    //  음 그래그래 이정도는 몬스터한테 하사 하도록하지

    //  기본 이동 속도 기준치 (행동 속도 배율이 곱해지는 원점 속도)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Movement")
    float BaseMoveSpeed = 600.0f;

    //  중복 사망 처리 방지 플래그
    UPROPERTY(BlueprintReadOnly, Category = "MEO|Combat")
    bool bIsDeadHandled = false;
};
