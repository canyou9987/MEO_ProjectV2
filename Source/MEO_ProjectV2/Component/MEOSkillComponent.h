// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MEO_ProjectV2/DataStruct/MEOCombatTypes.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOSkillComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOSkillSlotUpdated, int32, SkillSlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOSpiritAuraToggled, int32, SkillSlotIndex, bool, bIsActive);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(
    FOnMEOSkillExecuted,
    int32, SkillSlotIndex,
    FName, ActiveSkillRowName,
    const FMEODamagePacket&, PreparedDamagePacket,
    AActor*, TargetActor,
    FVector, TargetLocation
);

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class MEO_PROJECTV2_API UMEOSkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UMEOSkillComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason)override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const override;
public:
    //  액티브 스킬 및 보조 젬 마스터 데이터 테이블 등록
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void SetSkillDataTables(UDataTable* InActiveSkillDataTable, UDataTable* InSupportGemDataTable);

    //  퀵슬룻(0~8)에 액티브 스킬 젬 장착
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    bool SocketActiveSkill(int32 SkillSlotIndex, FName ActiveSkillRowName, int32 SkillLevel = 1);

    //  퀵슬룻에서 액티브 스킬 및 연결된 보조 젬 일괄 헤제
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    bool UnsocketActiveSkill(int32 SkillSlotIndex);

    //  특정 슬룻의 액티브 스킬과 보조 젬 간 태그 호환성 및 중복 여부 검증
    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    bool CanSocketSupportGem(int32 SkillSlotIndex, FName SupportGemRowName)const;

    //  특정 슬룻에 보조 젬 직력 연결 (최대 MaxSupportLinksPerSkill개)
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    bool SocketSupportGem(int32 SkillSlotIndex, FName SupportGemRowName);

    //  특정 슬룻의 보조 젬 제거
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    bool UnsocketSupportGem(int32 SkillSlotIndex, int32 SupportSocketIndex);

    //  플레이어 입력에 의한 퀵슬룻 스킬 시전 (오라/정신력 스킬일 경우 On/Off 토글)
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    bool TryActivateSkill(int32 SkillSlotIndex, AActor* TargetActor = nullptr, FVector TargetLocation = FVector::ZeroVector);

    //  UMEOTriggerSubsystem 메타 젬 조건 충족 시 자동 발동 진입점
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    bool ExecuteTriggeredSkill(FName ActiveSkillRowName, AActor* TargetActor = nullptr, FVector TargetLocation = FVector::ZeroVector);

    //  특정 슬룻에 연결된 모든 보조 젬의 자원 소모 배율을 반영한 최종 FMEOResourceCost 계산
    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    bool BuildSkillResourceCost(int32 SkillSlotIndex, FMEOResourceCost& OutResourceCost) const;

    //  특정 슬룻의 현재 스탯 + 액티브 + 보조 젬 뮤테이터가 합산된 데미지 패킷 조립
    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    bool BuildSkillDamagePacket(int32 SkillSlotIndex, AActor* TargetActor, FMEODamagePacket& OutDamagePacket) const;

    //  세이브 파일 저장용 데이터 추출
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void ExportSkillsForSave(TArray<FMEOSocketedSkillInstance>& OutSavedSkills)const;

    //  세이브 파일 로드 시 상태 복원 (메타 트리거 바인딩 자동 재등록)
    UFUNCTION(BlueprintCallable, Category = "MEO|Skill")
    void RestoreSkillsFromSave(const TArray<FMEOSocketedSkillInstance>& InSavedSkills);

    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    bool GetSocketedSkillAtSlot(int32 SkillSlotIndex, FMEOSocketedSkillInstance& OutSkillInstance) const;

    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    bool IsSpiritAuraActive(int32 SkillSlotIndex)const { return ActiveSpiritAuraSlots.Contains(SkillSlotIndex); }

    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    const TArray<FMEOSocketedSkillInstance>& GetAllSocketedSkills() const { return SocketedSkills; }

    //  UI 및 캐릭터 연출/투사체 스폰 연동 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOSkillSlotUpdated OnSkillSlotUpdated;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOSpiritAuraToggled OnSpiritAuraToggled;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOSkillExecuted OnSkillExecuted;

    //  스킬 UI 조회용 Getter
    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    UDataTable* GetActiveSkillDataTable() const { return ActiveSkillDataTable; }

    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    UDataTable* GetSupportGemDataTable() const { return SupportGemDataTable; }

    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    int32 GetMaxQuickSlots() const { return MaxQuickSlots; }

    UFUNCTION(BlueprintPure, Category = "MEO|Skill")
    int32 GetMaxSupportLinksPerSkills() const { return MaxSupportLinksPerSkill; }

private:
    UFUNCTION()
    void OnRep_SocketedSkills();

    UFUNCTION()
    void OnRep_ActiveSpiritAuraSlots();

    //  슬룻 인덱스 유효성 검사 (0~ MaxQuickSlots -1)
    bool IsValidSlotIndex(int32 SkillSlotIndex) const { return SkillSlotIndex >= 0 && SkillSlotIndex < MaxQuickSlots; }

    //  내부 배열에서 특정 퀵슬롯 엔트리 탐색
    FMEOSocketedSkillInstance* FindMutableSlotEntry(int32 SkillSlotIndex);
    const FMEOSocketedSkillInstance* FindSlotEntry(int32 SkillSlotIndex) const;

    //  슬룻 내 메타 트리거 보조 젬을 UMEOTriggerSubsystem에 등록/헤제 동기화
    void SyncMetaTriggerBindingsForSlot(int32 SkillSlotIndex);
    void ClearMetaTriggerBindingsForSlot(int32 SkillSlotIndex);

    //  퀵슬룻 최대 개수 (0~8,번 총 9개)
    UPROPERTY(EditDefaultsOnly, Category = "MEO|Skill")
    int32 MaxQuickSlots = 9;

    UPROPERTY(EditDefaultsOnly, Category = "MEO|Skill")
    int32 MaxSupportLinksPerSkill = 5;

    UPROPERTY()
    TObjectPtr<UDataTable> ActiveSkillDataTable = nullptr;

    UPROPERTY()
    TObjectPtr<UDataTable> SupportGemDataTable = nullptr;

    //  퀵슬룻에 장착된 액티브 및 보조 젬 구성 목록
    UPROPERTY(ReplicatedUsing = OnRep_SocketedSkills, VisibleAnywhere, Category = "MEO|Skill")
    TArray<FMEOSocketedSkillInstance> SocketedSkills;

    UPROPERTY(ReplicatedUsing = OnRep_ActiveSpiritAuraSlots, VisibleAnywhere, Category = "MEO|Skill")
    TArray<int32> ActiveSpiritAuraSlots;

    UFUNCTION()
    void HandleMetaSkillTriggered(AActor* CasterActor, FName SkillRowName, const FMEOTriggerEventContext& EventContext);
};
