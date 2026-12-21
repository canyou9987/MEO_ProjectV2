# WBP_CharacterSheet 캐릭터 스탯 창 연동

## 1. 작업 개요
* **브랜치:** `feature/CharacterSheet-UI`
* **목표:** PoE2 레퍼런스 기반 좌측 세로형 캐릭터 스탯 창(`WBP_CharacterSheet`) 구현 및 Zero-Tick 실시간 갱신 파이프라인 연동
* **기존 활용 에셋:** `IA_ToggleCharacterUI`, `EMEOUIWindowType::CharacterStats` (`AMEOPlayerController` 토글 바인딩 기존 구현 완료)

## 2. C++ 변경 및 신규 구현
<img width="2560" height="1440" alt="Unreal Engine 5 Screenshot 2026 12 21 - 14 00 41 92" src="https://github.com/user-attachments/assets/f3b4c87d-941e-4b95-ab18-1701235c21a2" />


### 2.1 `UMEOStatComponent` (`Component/MEOStatComponent.h/.cpp`)
* **`OnStatsRecalculated` 델리게이트 추가:** `FOnMEOStatsRecalculated` 선언 및 `OnRep_ResourcePool()` 말미에서 `Broadcast()` 호출
* 장비 교체, 무기 세트 스왑, 패시브 트리 투자로 `RecalculateAllStats()`가 실행될 때 UI가 Tick 없이 즉시 갱신되도록 구성

### 2.2 `UMEOCharacterSheetWidget` (`UI/MEOCharacterSheetWidget.h/.cpp`)
* `BindToStatComponent(UMEOStatComponent*)`로 `OnStatsRecalculated` 구독 및 `NativeDestruct()`에서 안전하게 해제
* `BindWidgetOptional` 기반으로 5개 구역(21개 `TextBlock`) 바인딩:
  * **능력치:** `StrengthText`, `DexterityText`, `IntelligenceText` (`Stat.Attribute.*`)
  * **자원 요약:** `LifeSummaryText`, `EnergyShieldSummaryText`, `ManaSummaryText`, `SpiritSummaryText`
  * **방어 요약:** `ArmorText`, `EvasionText`, `BlockText`
  * **저항 (2×2):** `FireResText`, `ColdResText`, `LightningResText`, `ChaosResText` (`CachedStatSnapshot.Resitances`)
  * **하단 상세 수치:** `DetailMaxLifeText`, `DetailMaxESText`, `DetailMaxManaText`, `DetailAccuracyText`, `DetailCritChanceText`, `DetailCritMultiText`, `DetailAttackSpeedText`

### 2.3 `UMEOMainHUDWidget` (`UI/MEOMainHUDWidget.h/.cpp`)
* `CharacterSheetWindowWidget` (`BindWidgetOptional`) 추가
* `NativeConstruct()` 초기 `Collapsed` 처리, `BindToCharacter()`에서 `StatComp` 연동, `SetWindowVisibility()`에서 `EMEOUIWindowType::CharacterStats` 분기 추가

## 3. UMG 조립 및 레이아웃
<img width="2560" height="1440" alt="Unreal Engine 5 Screenshot 2026 12 21 - 13 58 50 60" src="https://github.com/user-attachments/assets/4e4c412c-a817-4d27-999f-60af40ae17b2" />

* **`WBP_CharacterSheet` (`SizeBox 360×620`):** 어두운 반투명 `Border` + `VerticalBox` 구역 분리, 구역별 반투명 흰색 구분선 및 외곽선 추가, 하단 상세 수치는 `ScrollBox` 내부에 배치하고 라벨 `Fill(1.0)` + 값 `Auto` 우측 정렬 적용
* **`WBP_MainHUD`:** 좌측 상단(`ZOrder: 0`) 배치, `HealthProgressBar` / `HealthValueText`를 `ZOrder: 10`으로 설정해 체력 게이지가 항상 앞에 표시되도록 구성

## 4. 검증 결과 (PIE)
* 기본 상태: `STR/DEX/INT 0`, `HP 100`, `Mana 50`, `Accuracy 1000`, `CritChance 5%`, `CritMulti 150%`, `AttackSpeed 1.00` 정상 출력
* `Item_IronSword` 착용 시: `Mana` `50 → 79`, `Fire` 저항 `0% → 58%`, 우측 마나 구체 `50 / 79` 즉시 동기화 확인
* `IA_ToggleCharacterUI` 단축키 토글 정상 동작 확인

## 5. 후속 점검 메모
* `Stat.Attribute.*`(STR/DEX/INT) 및 `Stat.BlockChance.Percent` 전용 스탯 태그 데이터 연동은 추후 스탯 확장 시 반영
* 전체 QA 단계에서 폰트/레이아웃 가독성 다듬기 및 기존 백로그(마나 코스트 차감/리젠, 액티브 해제 시 보조 젬 반환) 일괄 점검 예정
