// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "MEOSkillMenuWidget.generated.h"

class UMEOSkillComponent;
class UVerticalBox;
class UTextBlock;

UENUM()
enum class EMEOSkillButtonAction : uint8
{
    SelectSlot,
    SocketActiveGem,
    SocketSupportGem,
    UnsocketSupportGem
};

//  동적 생성 버튼에 슬롯 인덱스 / RowName 메타데이터를 담기 위한 경량 버튼
UCLASS()
class MEO_PROJECTV2_API UMEOSkillMenuActionButton : public UButton
{
	GENERATED_BODY()

public:
    EMEOSkillButtonAction ActionType = EMEOSkillButtonAction::SelectSlot;
    int32 SlotOrSocketIndex = INDEX_NONE;
    FName TargetRowName = NAME_None;

    DECLARE_MULTICAST_DELEGATE_OneParam(FOnActionButtonClicked, UMEOSkillMenuActionButton*);
    FOnActionButtonClicked OnActionClicked;

    void InitActionButton()
    {
        OnClicked.RemoveDynamic(this, &UMEOSkillMenuActionButton::HandleInternalClicked);
        OnClicked.AddDynamic(this, &UMEOSkillMenuActionButton::HandleInternalClicked);
    }

private:
    UFUNCTION()
    void HandleInternalClicked()
    {
        OnActionClicked.Broadcast(this);
    }
};

UCLASS()
class MEO_PROJECTV2_API UMEOSkillMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual void NativeConstruct() override;

    UFUNCTION(BlueprintCallable, Category = "MEO|SkillUI")
    void BindToSkillComponent(UMEOSkillComponent* InSkillComp);

    UFUNCTION(BlueprintCallable, Category = "MEO|SkillUI")
    void RefreshSkillMenu();

protected:
    //  좌측: 0~8번 퀵슬롯 목록
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UVerticalBox> SkillSlotListBox;

    //  중앙: 현재 선택된 슬롯 정보
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SelectedSlotText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ActiveSkillText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ResourceCostText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> UnsocketActiveButton;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UVerticalBox> LinkedSupportsBox;

    //  우측: 데이터 테이블 기반 액티브 / 보조 젬 목록
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UVerticalBox> ActiveGemListBox;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UVerticalBox> SupportGemListBox;

private:
    UFUNCTION()
    void HandleSkillSlotUpdated(int32 SkillSlotIndex);

    UFUNCTION()
    void HandleSpiritAuraToggled(int32 SkillSlotIndex, bool bIsActive);

    UFUNCTION()
    void HandleUnsocketActiveClicked();

    void HandleActionButtonClicked(UMEOSkillMenuActionButton* ClickedButton);

    UMEOSkillMenuActionButton* CreateLabeledButton(
        UVerticalBox* ParentBox,
        const FString& Label,
        EMEOSkillButtonAction ActionType,
        int32 Index,
        FName RowName,
        bool bEnabled = true
    );

    void RebuildSlotList();
    void RebuildSelectedSlotDetails();
    void RebuildGemCatalogs();

    UPROPERTY()
    TWeakObjectPtr<UMEOSkillComponent> BoundSkillComp;

    int32 SelectedSlotIndex = 0;
};
