// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEO_ProjectV2/Interface/MEOInteractableInterface.h"
#include "MEOLootItemActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class AMEOPlayerCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMEOLootItemInitialized, const FMEOInventoryItemInstance&, ItemData);

UCLASS()
class MEO_PROJECTV2_API AMEOLootItemActor : public AActor,public IMEOInteractableInterface
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMEOLootItemActor();

protected:
	virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

public:	
    //  서버에서 스폰 직후 아이템 인스턴스 주입 및 드랍 위치 산개 처리
    //  bApplyScatter: 드랍 시 true(무작위 산개), 스냅샷 복원 시 false(저장 위치 그대로)
    UFUNCTION(BlueprintCallable, Category = "MEO|Loot")
    void InitializeLootItem(const FMEOInventoryItemInstance& InItemInstance, const FVector& DropOrigin, bool bApplyScatter = true);

    UFUNCTION(BlueprintPure, Category = "MEO|Loot")
    bool IsPickedUp() const { return bIsPickedUp; }
    //  플레이어가 클릭/상호작용 시 인벤토리로 아이템 회수 시도 (서버 전용)
    UFUNCTION(BlueprintCallable, Category = "MEO|Loot")
    bool TryPickupByPlayer(AMEOPlayerCharacter* PickerPlayer);

    UFUNCTION(BlueprintPure, Category = "MEO|Loot")
    const FMEOInventoryItemInstance& GetItemInstance() const { return ItemInstance; }

    //  클라이언트 UI(바닥 아이템 이름표/희귀도 광선) 갱신용 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOLootItemInitialized OnLootItemInitialized;

public:
    //  IMEOInventoryItemInstance 구현
    virtual bool Interact_Implementation(APlayerController* Interactor) override;
    virtual bool CanInteract_Implementation(const APlayerController* Interactor) const override;
    virtual float GetInteractRange_Implementation() const override;
    virtual FText GetInteractPromptText_Implementation() const override;

protected:
    UFUNCTION()
    void OnRep_ItemInstance();

    //  블루프린트/UI에서 희귀도별 빛기동(Beam) 및 이름표 색상을 연출할 수 있는 훅
    UFUNCTION(BlueprintImplementableEvent, Category = "MEO|Loot")
    void BP_OnLootVisualUpdated(const FMEOInventoryItemInstance& UpdatedItem);  //  이거는 C++에서 작업을 안하는건가?

    /*
    * 대답:
    BlueprintImplementableEvent는 C++에서는 선언만 하고 구현부를 작성하지 않는 전용 지정자입니다.
    C++(OnRep_ItemInstance)은 서버로부터 복제된 아이템 등급·이름 데이터를 전달하는 트리거 역할만 맡고,
    실제 바닥에 쏘아 올리는 나이아가라 빛기둥(Beam) 색상, 드랍 효과음, 3D 메시 교체 같은 아트·연출 작업은
    블루프린트 자식 클래스(BP_MEOLootItemActor)에서 C++ 경로 하드코딩 없이 유연하게 연결할 수 있도록 열어둔 훅(Hook)입니다.
    */

    void HandleAutoDespawn();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<USphereComponent> InteractionSphere;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MEO|Components")
    TObjectPtr<UStaticMeshComponent> ItemMesh;

    //  서버,클라이언트 복제되는 실제 전리품 데이터
    UPROPERTY(ReplicatedUsing = OnRep_ItemInstance, BlueprintReadOnly, Category = "MEO|Loot")
    FMEOInventoryItemInstance ItemInstance;

    //  여러 아이템이 동시에 떨어질 때 겹침 방지용 최대 산개 반경
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Loot")
    float DropScatterRadius = 90.0f;

    //  플레이어가 아이템을 주울 수 있는 최대 허용 거리
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Loot")
    float MaxPickupDistance = 260.0f;

    //  방치된 전리품 자동 소멸 시간 (초)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MEO|Loot")
    float AutoDespawnLifeSpan = 300.0f;

private:
    bool bIsPickedUp = false;
    FTimerHandle TimerHandle_AutoDespawn;
};
