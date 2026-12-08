// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "MEO_ProjectV2/Character/MEOCharacterBase.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOPlayerCharacter.generated.h"

class UMEOInventoryComponent;
class UMEOPassiveTreeComponent;
class AMEOPlayerState;
class UDataTable;

UCLASS()
class MEO_PROJECTV2_API AMEOPlayerCharacter : public AMEOCharacterBase
{
	GENERATED_BODY()

public:
    AMEOPlayerCharacter();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    //------------------------------------------------------------
	//  [세션 영구 데이터(PlayerState) 초기화 및 백업 파이프 라인]
    //------------------------------------------------------------
    //  근데 영구 데이터를 PlayerState라 칭하는게 맞나? 레벨 이동하면서도 유지되는 곧은 인스턴스잖아?그러면 인스턴스에다 저장하고 불러와야하는거 아니야?
    //  게임을 하고있는 동안에는 PlayerState가 유지시켜줄수는 있지만,레벨을 이동하게 될경우 초기화 되지않나?
    //  인스턴스는 런타임 기간동안 쭉 유지되는 놈 아닌가?

    //  스폰,리스폰 시 PlayerState(SSOT)의 데이터를 4대 Layer 3 컴포넌트로 일괄 복원
    UFUNCTION(BlueprintCallable, Category = "MEO|Persistence")
    void InitializeFromPlayerState(AMEOPlayerState* InPlayerState);

    //  인벤토리,패시브,스킬 변경 시 최신 상태를 PlayerState에 즉시 백업
    UFUNCTION(BlueprintCallable, Category = "MEO|Persistence")
    void BackupStateToPlayerState();

    //------------------------------------------------------------
    //  [PlayerController 서버 RPC 실행 엔트리포인트]
    //------------------------------------------------------------

    //  스킬 슬룻 시전 실행 (MEOSkillComponent 파이프라인 호출)
    UFUNCTION(BlueprintCallable, Category = "MEO|Actions")
    bool ExecuteSkillCastFromController(int32 SkillSlotIndex, const FVector& TargetLocation, AActor* TargetActor);

    //  구르기(회피) 실행 (방향 회전,무적 프레임 및 이동 추진력 처리)
    UFUNCTION(BlueprintCallable, Category = "MEO|Actions")
    bool ExecuteDodgeRoll(const FVector& RollDirection);

    // Dual Spec 1번 <-> 2번 무기 세트 스왑 및 스탯,패시브 원자적 계산
    UFUNCTION(BlueprintCallable, Category = "MEO|Actions")
    void ExecuteWeaponSwap();

    //  그 스킬 실행 부분은 안해도 되는걸까?
    //  WASD조작 기준으로 마우스 좌,중,우 키보드 Q,E,R,F,C 에 할당되있는 스킬 시전이나 공격 같은거 말이야.
    //  포션 마시기나,포탈열기, 뭐 기타 등등은?
    //  생각해보니 이것들 지금 할수잇는것들이 아닌데?

    //------------------------------------------------------------
    //  [플레이어 전용 컴포넌트 Getter]
    //------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "MEO|Components")
    UMEOInventoryComponent* GetInventoryComponent() const {return InventoryComponent;}

    UFUNCTION(BlueprintPure, Category = "MEO|Components")
    UMEOPassiveTreeComponent* GetPassiveTreeComponent() const { return PassiveTreeComponent; }

    UFUNCTION(BlueprintPure, Category = "MEO|Cobat")
    bool IsDodgeRolling() const { return bIsDodgeRolling; }

    //  피격 정산 오버라이드: 구르기 무적(i-Frame) 구간일 경우 피해 무효화
    virtual bool ReceiveDamagePacket(FMEODamagePacket& InOutDamagePacket) override;

protected:

    //  스킬 발동 오버라이드: 투사체 스폰 또는 근접,범위 판정 분기
    virtual void HandleSkillExecuted(
        int32 SkillSlotIndex,
        FName ActiveSkillRowName,
        const FMEODamagePacket& PreparedDamagePacket,
        AActor* TargetActor,
        FVector TargetLocation
    )override;

    //  사망 처리 오버라이드: 사망 직전 최종 인벤토리/스킬/패시브 상태를 PlayerState에 보존
    virtual void HandleDeath(AActor* KillerActor) override;

    //------------------------------------------------------------
    //  [컴포넌트 변화 감지 콜백 (PlayerState 백업 및 스탯 동기화)]
    //------------------------------------------------------------

    UFUNCTION()
    void HandleInventoryOrEquipmentChanged();

    UFUNCTION()
    void HandleEquipmentSlotChanged(EMEOEquipmentSlot ChangeSlot);

    UFUNCTION()
    void HandleWeaponSetSwapped(int32 NewWeaponSetIndex);

    UFUNCTION()
    void HandlePassiveNodeChanged(FName NodeId, int32 WeaponSetIndex);

    UFUNCTION()
    void HandleSkillSlotUpdated(int32 SkillSlotIndex);

    //  구르기 무적 및 동작 종료 타이머 콜백
    void EndDodgeRollFrames();
    void EndDodgeRoll();

    //------------------------------------------------------------
    //  [플레이어 전용 내장 컴포넌트]
    //------------------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UMEOInventoryComponent> InventoryComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UMEOPassiveTreeComponent> PassiveTreeComponent;

    //------------------------------------------------------------
    //  [마스터 데이터 테이블 레퍼런스 (블루프린트 디폴트 주입)]
    //------------------------------------------------------------

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|DataTables")
    TObjectPtr<UDataTable> ItemBaseDataTable = nullptr;         //  <- 아이템 베이스 데이터? 장비의경우 개조전의 상태를 말한건가?

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|DataTables")
    TObjectPtr<UDataTable> AffixDataTable = nullptr;            //  <- 화폐 그니깐 액잘티드 오브 같은걸 말하는건가?

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|DataTables")
    TObjectPtr<UDataTable> PassiveDataTable = nullptr;          //  <- 패시브 트리 뿌리에 들어갈 데이터가 어떤건지 가져오는건가?

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|DataTables")
    TObjectPtr<UDataTable> ActiveSkillDataTable = nullptr;      //  <- 액티브 스킬 원형 을 가져오는것 같고

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|DataTables")
    TObjectPtr<UDataTable> SupportGemDataTable = nullptr;       //  <- 보조젬 원형을 가져오는 걸로 보임

    //  마스터 이니깐 모든 원형 틀 같은걸 가져오는건가?

    //------------------------------------------------------------
    //  [마스터 데이터 테이블 레퍼런스 (블루프린트 디폴트 주입)]
    //------------------------------------------------------------

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Dodge")
    float DodgeRollImpulse = 1200.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Dodge")
    float DodgeRollDuration = 0.45f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Dodge")
    float DodgeIFrameDuration = 0.27f;

    UPROPERTY(BlueprintReadOnly, Category = "MEO|Dodge")
    bool bIsDodgeRolling = false;

    UPROPERTY(BlueprintReadOnly, Category = "MEO|Dodge")
    bool bHasDodgeIFrames = false;

private:
    FTimerHandle TimerHandle_DodgeFrames;
    FTimerHandle TimerHandle_DodgeEnd;

};
