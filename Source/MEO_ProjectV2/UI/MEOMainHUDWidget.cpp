// Fill out your copyright notice in the Description page of Project Settings.


#include "MEO_ProjectV2/UI/MEOMainHUDWidget.h"
#include "MEO_ProjectV2/UI/MEOInventoryWidget.h"
#include "MEO_ProjectV2/Component/MEOStatComponent.h"
#include "MEO_ProjectV2/Component/MEOInventoryComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "MEO_ProjectV2/UI/MEOPassiveTreeWidget.h"
#include "MEO_ProjectV2/Component/MEOPassiveTreeComponent.h"
#include "MEO_ProjectV2/UI/MEOSkillMenuWidget.h"
#include "MEO_ProjectV2/Component/MEOSkillComponent.h"
#include "MEO_ProjectV2/UI/MEOSkillBarWidget.h"
#include "MEO_ProjectV2/UI/MEOCharacterSheetWidget.h"
#include "MEO_ProjectV2/UI/MEOMonsterInfoWidget.h"
#include "MEO_ProjectV2/UI/MEOStashWidget.h"
#include "MEO_ProjectV2/GameMode/MEOPlayerState.h"

void UMEOMainHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();

    //  시작 시 인벤토리 창은 숨김 처리
    if (InventoryWindowWidget)
    {
        InventoryWindowWidget->SetVisibility(ESlateVisibility::Collapsed);
    }

    if (PassiveTreeWindowWidget)
    {
        PassiveTreeWindowWidget->SetVisibility(ESlateVisibility::Collapsed);
    }

    if (SkillMenuWindowWidget)
    {
        SkillMenuWindowWidget->SetVisibility(ESlateVisibility::Collapsed);
    }
    if (CharacterSheetWindowWidget)
    {
        CharacterSheetWindowWidget->SetVisibility(ESlateVisibility::Collapsed);
    }

    if (StashWindowWidget)
    {
        StashWindowWidget->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UMEOMainHUDWidget::BindToCharacter(APawn* TargetCharacter)
{
    if (BoundStatComp.IsValid())
    {
        BoundStatComp->OnHealthChanged.RemoveDynamic(this, &UMEOMainHUDWidget::HandleHealthChanged);
        BoundStatComp->OnManaChanged.RemoveDynamic(this, &UMEOMainHUDWidget::HandleManaChanged);
        BoundStatComp->OnEnergyShieldChanged.RemoveDynamic(this, &UMEOMainHUDWidget::HandleEnergyShieldChanged);
    }

    if (!IsValid(TargetCharacter))
    {
        return;
    }

    //  1. 스텟 컴포넌트(체력/마나/ES) 바인딩 및 초기값 즉시 동기화
    if (UMEOStatComponent* StatComp = TargetCharacter->FindComponentByClass<UMEOStatComponent>())
    {
        BoundStatComp = StatComp;
        StatComp->OnHealthChanged.AddDynamic(this, &UMEOMainHUDWidget::HandleHealthChanged);
        StatComp->OnManaChanged.AddDynamic(this, &UMEOMainHUDWidget::HandleManaChanged);
        StatComp->OnEnergyShieldChanged.AddDynamic(this, &UMEOMainHUDWidget::HandleEnergyShieldChanged);

        const FMEOResourcePool& Pool = StatComp->GetResourcePool();
        HandleHealthChanged(Pool.CurrentHealth, Pool.MaxHealth);
        HandleManaChanged(Pool.CurrentMana, Pool.MaxMana);
        HandleEnergyShieldChanged(Pool.CurrentEnergyShield, Pool.MaxEnergyShield);

        // 6. 캐릭터 스텟창 바인딩
        if (CharacterSheetWindowWidget)
        {
            CharacterSheetWindowWidget->BindToStatComponent(StatComp);
        }
    }

    //  2. 인벤토리 컴포넌트 바인딩
    if (InventoryWindowWidget)
    {
        if (UMEOInventoryComponent* InvComp = TargetCharacter->FindComponentByClass<UMEOInventoryComponent>())
        {
            InventoryWindowWidget->BindToInventoryComponent(InvComp);
        }
    }

    //  3. 패시브 트리 컴포넌트 바인딩
    if (PassiveTreeWindowWidget)
    {
        if (UMEOPassiveTreeComponent* PassiveComp = TargetCharacter->FindComponentByClass<UMEOPassiveTreeComponent>())
        {
            PassiveTreeWindowWidget->BindToPassiveTreeComponent(PassiveComp);
        }
    }

    //  4. 스킬 메뉴 바인딩
    if (SkillMenuWindowWidget)
    {
        if (UMEOSkillComponent* SkillComp = TargetCharacter->FindComponentByClass<UMEOSkillComponent>())
        {
            SkillMenuWindowWidget->BindToSkillComponent(SkillComp);
        }
    }

    // 5. 하단 스킬 바 바인딩
    if (SkillBarWidget)
    {
        SkillBarWidget->BindToCharacter(TargetCharacter);
    }

    // 6. 창고 인벤토리 창 바인딩
    if (StashWindowWidget)
    {
        AMEOPlayerState* PS = TargetCharacter->GetPlayerState<AMEOPlayerState>();
        if (!PS)
        {
            if (AController* OwnerPC = Cast<AController>(TargetCharacter->GetOwner()))
            {
                PS = OwnerPC->GetPlayerState<AMEOPlayerState>();
            }
        }

        UMEOInventoryComponent* InvComp = TargetCharacter->FindComponentByClass<UMEOInventoryComponent>();
        StashWindowWidget->BindToPlayerState(PS, InvComp);
    }
}

void UMEOMainHUDWidget::SetWindowVisibility(EMEOUIWindowType WindowType, bool bVisible)
{
    if (WindowType == EMEOUIWindowType::Inventory && InventoryWindowWidget)
    {
        InventoryWindowWidget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (bVisible)
        {
            InventoryWindowWidget->RefreshInventoryGrid();
        }
    }
    else if (WindowType == EMEOUIWindowType::PassiveTree && PassiveTreeWindowWidget)
    {
        PassiveTreeWindowWidget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (bVisible)
        {
            PassiveTreeWindowWidget->RefreshPassiveTree();
        }
    }
    else if (WindowType == EMEOUIWindowType::SkillMenu && SkillMenuWindowWidget)
    {
        SkillMenuWindowWidget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (bVisible)
        {
            SkillMenuWindowWidget->RefreshSkillMenu();
        }
    }
    else if (WindowType == EMEOUIWindowType::CharacterStats && CharacterSheetWindowWidget)
    {
        CharacterSheetWindowWidget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (bVisible)
        {
            CharacterSheetWindowWidget->RefreshCharacterSheet();
        }
    }
    else if (WindowType == EMEOUIWindowType::Stash && StashWindowWidget)
    {
        StashWindowWidget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (bVisible)
        {
            StashWindowWidget->RefreshStashGrid();
        }
    }
}

void UMEOMainHUDWidget::SetTargetMonsterInfo(AActor* TargetMonster)
{
    if (MonsterInfoWidget)
    {
        MonsterInfoWidget->SetTargetMonster(TargetMonster);
    }
}

bool UMEOMainHUDWidget::IsUIWindowVisible(EMEOUIWindowType WindowType) const
{
    UUserWidget* TargetWidget = nullptr;

    switch (WindowType)
    {
    case EMEOUIWindowType::Inventory:
        TargetWidget = InventoryWindowWidget;
        break;
    case EMEOUIWindowType::PassiveTree:
        TargetWidget = PassiveTreeWindowWidget;
        break;
    case EMEOUIWindowType::SkillMenu:
        TargetWidget = SkillMenuWindowWidget;
        break;
    case EMEOUIWindowType::CharacterStats:
        TargetWidget = CharacterSheetWindowWidget;
        break;
    case EMEOUIWindowType::WorldMap:
        //TargetWidget = WorldMapWidget
        break;
    case EMEOUIWindowType::Stash:
        TargetWidget = StashWindowWidget;
        break;
    default:
        return false;
    }

    return IsValid(TargetWidget) && TargetWidget->IsVisible();
}

void UMEOMainHUDWidget::HandleHealthChanged(float CurrentValue, float MaxValue)
{
    const float Percent = (MaxValue > 0.0f) ? FMath::Clamp(CurrentValue / MaxValue, 0.0f, 1.0f) : 0.0f;
    if (HealthProgressBar)
    {
        HealthProgressBar->SetPercent(Percent);
    }
    if (HealthValueText)
    {
        HealthValueText->SetText(FText::FromString(FString::Printf(TEXT("%0.0f / %0.0f"), CurrentValue, MaxValue)));
    }
}

void UMEOMainHUDWidget::HandleManaChanged(float CurrentValue, float MaxValue)
{
    const float Percent = (MaxValue > 0.0f) ? FMath::Clamp(CurrentValue / MaxValue, 0.0f, 1.0f) : 0.0f;
    if (ManaProgressBar)
    {
        ManaProgressBar->SetPercent(Percent);
    }
    if (ManaValueText)
    {
        ManaValueText->SetText(FText::FromString(FString::Printf(TEXT("%0.0f / %0.0f"), CurrentValue, MaxValue)));
    }
}

void UMEOMainHUDWidget::HandleEnergyShieldChanged(float CurrentValue, float MaxValue)
{
    const float Percent = (MaxValue > 0.0f) ? FMath::Clamp(CurrentValue / MaxValue, 0.0f, 1.0f) : 0.0f;
    if (EnergyShieldProgressBar)
    {
        EnergyShieldProgressBar->SetPercent(Percent);
    }
}
