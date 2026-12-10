// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/DataStruct/MEOCombatTypes.h"
#include "MEOProjectileBase.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UNiagaraComponent;

UCLASS()
class MEO_PROJECTV2_API AMEOProjectileBase : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMEOProjectileBase();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
public:	
	//----------------------------------------------------------------------
    //  [오브젝트 풀링 활성화 및 초기화 API]
    //----------------------------------------------------------------------

    //  풀에서 꺼내 발사할 때 호출: 위치,회전,데미지 패킷,투사체 옵션을 일괄 주입
    UFUNCTION(BlueprintCallable, Category = "MEO|Projectile")
    virtual void ActivateProjectile(
        const FVector& SpawnLocation,
        const FVector& LaunchDirection,
        const FMEODamagePacket& InDamagePacket,
        AActor* InHomingTarget = nullptr,
        float InSpeed = 1800.0f,
        int32 InPierceCount = 0,
        float InExplosionRadius = 0.0f,
        float InMaxLifeSpan = 3.0f
    );

    //  충돌 소멸 또는 수명 만료 시 상태를 리셋하고 UMEOPoolingSubsystem으로 반납
    UFUNCTION(BlueprintCallable, Category = "MEO|Projectile")
    virtual void DeactiveAndReturnToPool();

    UFUNCTION(BlueprintPure, Category = "MEO|Projectile")
    bool IsProjectileActive() const { return bIsActiveInWorld; }

protected:
    //  충돌 오버렙 콜백
    UFUNCTION()
    void HandleSphereBeginOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );

    UFUNCTION()
    void HandleSphereHit(
        UPrimitiveComponent* HitComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        FVector NormalImpulse,
        const FHitResult& Hit
    );


    //  폭발 반경(AoE) 내 적 일괄 피격 처리
    void TriggerAoEExplosion(const FVector& ExplosionCenter);

    //  피격 가능한 적대 캐릭터인지 판별 (발사자 본인 및 동일 진영 제외)
    bool IsVaildEntryTarget(AActor* CandidateActor) const;

    //----------------------------------------------------------------------
    //  [오브젝트 풀링 활성화 및 초기화 API]
    //----------------------------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<USphereComponent> CollisionSphere;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

    //----------------------------------------------------------------------
    //  [런타임 투사체 상태]
    //----------------------------------------------------------------------

    UPROPERTY(BlueprintReadOnly, Category = "MEO|Projectile")
    FMEODamagePacket CachedDamagePacket;

    UPROPERTY(BlueprintReadOnly, Category = "MEO|Projectile")
    int32 RemainingPierceCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "MEO|Projectile")
    float ExplosionRadius = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "MEO|Projectile")
    bool bIsActiveInWorld = false;

private:
    //  관통 투사체가 동일한 대상을 중복 타격하지 않도록 기록하는 캐시
    UPROPERTY()
    TArray<TWeakObjectPtr<AActor>> AlreadyHitActors;

    FTimerHandle TimerHandle_LifeSpan;
};
