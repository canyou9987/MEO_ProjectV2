// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEO_ProjectV2/DataStruct/MEOItemTypes.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOChestActor.generated.h"

class UStaticMeshComponent;
class APlayerController;
class UDataTable;
class AMEOChestActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnMEOChestLootDropped,
    AMEOChestActor*, OpenedChest,
    FVector, DropLocation,
    const TArray<FMEOInventoryItemInstance>&, DroppedItems
);

UCLASS()
class MEO_PROJECTV2_API AMEOChestActor : public AActor,public IMEOInteractableInterface
{
	GENERATED_BODY()
	
public:	
	AMEOChestActor();

	virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimePropse) const override;

    // IMEOInteractableInterface 구현
    virtual bool Interact_Implementation(APlayerController* Interactor) override;
    virtual bool CanInteract_Implementation(const APlayerController* Interactor) const override;
    virtual float GetInteractRange_Implementation() const override;
    virtual FText GetInteractPromptText_Implementation() const override;

    UFUNCTION(BlueprintPure, Category = "MEO|Chest")
    bool IsOpened() const { return bIsOpened; }

    UFUNCTION(BlueprintPure, Category = "MEO|Chest")
    EMEOItemRarity GetChestRarity() const { return ChestRarity; }

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOChestLootDropped OnChestLootDropped;

protected:
    UFUNCTION()
    void OnRep_IsOpened();

    UFUNCTION()
    void OnRep_ChestRarity();

    void ApplyChestState();
    void ApplyRarityDefaults();
    void ApplyRarityVisuals();

    //  서버에서 최초 개봉 시 1회 호출 (루팅 테이블 드랍 및 이펙트 연결)
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Chest")
    void BP_OnChestOpened(APlayerController* Interactor);

    //  열림/닫힘 비주얼 동기화 (복원 시에도 호출)
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Chest")
    void BP_OnChestStateApplied(bool bOpened);

    //  등급에 따른 발광/텍스트 컬러 변경용 훅 (텍스트 자체는 변경하지 않음)
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Chest")
    void BP_OnChestRarityApplied(EMEOItemRarity NewRarity);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> ChestMesh = nullptr;

    UPROPERTY(ReplicatedUsing = OnRep_IsOpened, VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Chest")
    bool bIsOpened = false;

    //  맵 스냅샷에 사용할 고유 키 (비워두면 GetFName() 자동 사용)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest")
    FName SnapshotId = NAME_None;

    //  상자 자체 IIQ/IIR 보정 (추후 루트 생성 서브시스템 연동용)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest|Loot")
    float BonusIIQ = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest|Loot")
    float BonusIIR = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest|Loot")
    float InteractRange = 260.0f;

    UPROPERTY(ReplicatedUsing = OnRep_ChestRarity, EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest")
    EMEOItemRarity ChestRarity = EMEOItemRarity::Normal;

    //  true면 BeginPlay에서 에디터 지정값 대신 등급별 기본 IIQ/IIR을 자동 셋팅
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest|Loot")
    bool bUseRarityDefaultLootBonus = true;

    void SpawnChestLoot(const APawn* OpenerPawn);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Chest|Loot")
    int32 BaseDropRolls = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Chest|DataTables")
    TObjectPtr<UDataTable> LootDropTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Chest|DataTables")
    TObjectPtr<UDataTable> ItemBaseDataTable = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Chest|DataTables")
    TObjectPtr<UDataTable> AffixDataTable = nullptr;

    //  상자 중심으로부터 전리품이 떨어질 전방 오프셋 거리
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest|Loot")
    float LootDropForwardOffset = 110.0f;

    //  상자 주변 랜덤 산개 반경 (0이면 정면 한 지점 기준)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MEO|Chest|Loot")
    float LootDropRandomRadius = 40.0f;

private:
    FName GetEffectiveSnapshotId() const;
};
