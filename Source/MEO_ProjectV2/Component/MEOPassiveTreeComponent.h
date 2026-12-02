// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MEO_ProjectV2/DataStruct/MEODataTypes.h"
#include "MEOPassiveTreeComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMEOPassiveNodeChanged, FName, NodeId, int32, WeaponSetIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnMEOPassivePointsChanged, int32, UnspentCommonPoints, int32, UnspentWeaponSet1Points, int32, UnspentWeaponSet2Points);

UCLASS( ClassGroup=(MEO), meta=(BlueprintSpawnableComponent) )
class MEO_PROJECTV2_API UMEOPassiveTreeComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UMEOPassiveTreeComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

public:	
    //  패시브 트리 마스터 데이터 테이블 등록
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void SetPassiveTreeDataTable(UDataTable* InPassiveTreeDataTable);

    //  캐릭터 직업 시작 노드 초기화 (최초 생성 시 루트 노드 1개 활성화)
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void InitializeStartingNode(FName StartingNodeId);

    //  패시브 포인트 지급 (레벨업 또는 퀘스트 보상)
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void AddPassivePoints(int32 CommonPointsToAdd, int32 WeaponSetPointsToAdd = 0);

    //  특정 노드 투자 가능 여부 검증 (WeaponSetIndex: 0 = 공용, 1 = 무기세트 1, 2 = 무기세트 2)
    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    bool CanAllocateNode(FName NodeId, int32 WeaponSetIndex = 0) const;

    //  패시브 노드 투자 실행
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    bool AllocateNode(FName NodeId, int32 WeaponSetIndex = 0);

    //  특정 노드 환불 가능 여부 검증 (제거 시 그래프 단절 여부 BFS 검사 포함)
    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    bool CanRefundNode(FName NodeId, int32 WeaponSetIndex = 0) const;

    //  패시브 노드 환불 및 포인트 반환 실행
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    bool RefundNode(FName NodId, int32 WeaponSetIndex = 0);

    //  무기 세트 전환 동기화 (MEOInventoryComponent::SwapWeaponSet에서 호출)
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void SetActiveWeaponSet(int32 NewWeaponSetIndex);

    //  현재 활성화된 무기 세트 기준 적용 중인 전체 패시브 노드 목록 반환 (Common + ActiveSet)
    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    TArray<FName> GetActivePassiveNodes() const;

    //  세이브 파일 저장용 데이터 추출
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void ExportPassiveTreeForSave(
        FMEOPlayerLevelData& InOutLevelData,
        TArray<FName>& OutCommonNodes,
        TArray<FName>& OutWeaponSet1Nodes,
        TArray<FName>& OutWeaponSet2Nodes
    )const;

    //  세이브 파일 로드시 상태 복원
    UFUNCTION(BlueprintCallable, Category = "MEO|PassiveTree")
    void RestorePassiveTreeFromSave(
        const FMEOPlayerLevelData& InOutLevelData,
        const TArray<FName>& InCommonNodes,
        const TArray<FName>& InWeaponSet1Nodes,
        const TArray<FName>& InWeaponSet2Nodes
    );

    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    int32 GetUnspentCommonPoints() const { return UnspentCommonPoints; }

    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    int32 GetUnspentWeaponSet1Points() const { return UnspentWeaponSet1Points; }

    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    int32 GetUnspentWeaponSet2Points() const { return UnspentWeaponSet2Points; }

    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    const TArray<FName>& GetCommonPassiveNodes() const { return CommonPassiveNodes; }

    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    const TArray<FName>& GetWeaponSet1PassiveNodes() const { return WeaponSet1PassiveNodes; }

    UFUNCTION(BlueprintPure, Category = "MEO|PassiveTree")
    const TArray<FName>& GetWeaponSet2PassiveNodes() const { return WeaponSet2PassiveNodes; }

    // UI 갱신용 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOPassiveNodeChanged OnPassiveNodeAllocated;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOPassiveNodeChanged OnPassiveNodeRefunded;

    UPROPERTY(BlueprintAssignable, Category = "MEO|Events")
    FOnMEOPassivePointsChanged OnPassivePointsChanged;

private:
    UFUNCTION()
    void OnRep_PassiveNodes();

    UFUNCTION()
    void OnRep_PassivePoints();

    //  특정 무기 세트 관점에서 활성화되어 있는 전체 노드 집합 수정
    TSet<FName>GatherNodeSetForBranch(int32 WeaponSetIndex) const;

    //  노드 제거 후에도 모든 활성 노드가 시작 노드(ClassStart)와 연결되어 있는지 BFS 검증
    bool IsGraphConnectedAfterRemoval(const TSet<FName>& RemainingNodes) const;

    //  MEOStatComponent 및 MEOInventoryComponent와 스탯 재계산 동기화
    void NotifyStatsRecalcualtion();

    UPROPERTY()
    TObjectPtr<UDataTable> PassiveTreeDataTable = nullptr;

    //  시작 루트 노드 ID (환불 불가 기준점)
    UPROPERTY(Replicated, VisibleAnywhere, Category = "MEO|PassiveTree")
    FName RootStartingNodeId = NAME_None;

    UPROPERTY(ReplicatedUsing = OnRep_PassivePoints, VisibleAnywhere, Category = "MEO|PassiveTree")
    int32 UnspentCommonPoints = 0;

    UPROPERTY(ReplicatedUsing = OnRep_PassivePoints, VisibleAnywhere, Category = "MEO|PassiveTree")
    int32 UnspentWeaponSet1Points = 0;

    UPROPERTY(ReplicatedUsing = OnRep_PassivePoints, VisibleAnywhere, Category = "MEO|PassiveTree")
    int32 UnspentWeaponSet2Points = 0;

    //  공용 패시브 노드 목록
    UPROPERTY(ReplicatedUsing = OnRep_PassiveNodes, VisibleAnywhere, Category = "MEO|PassiveTree")
    TArray<FName> CommonPassiveNodes;

    //  1번 무기 세트 전용 분기 노드 목록
    UPROPERTY(ReplicatedUsing = OnRep_PassiveNodes, VisibleAnywhere, Category = "MEO|PassiveTree")
    TArray<FName> WeaponSet1PassiveNodes;

    //  2번 무기 세트 전용 분기 노드 목록
    UPROPERTY(ReplicatedUsing = OnRep_PassiveNodes, VisibleAnywhere, Category = "MEO|PassiveTree")
    TArray<FName> WeaponSet2PassiveNodes;

    //  현재 활성 무기 세트 (1 또는 2)
    UPROPERTY(Replicated, VisibleAnywhere, Category = "MEO|PassiveTree")
    int32 ActiveWeaponSet = 1;
};
