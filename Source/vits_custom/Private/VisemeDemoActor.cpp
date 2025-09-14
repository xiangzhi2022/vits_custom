#include "VisemeDemoActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "VisemePlayerComponent.h"
#include "Misc/Paths.h"
#include "VitsCustomBlueprintLibrary.h"
#include "TimerManager.h"

AVisemeDemoActor::AVisemeDemoActor()
{
    PrimaryActorTick.bCanEverTick = false;

    SkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
    RootComponent = SkeletalMesh;

    VisemePlayer = CreateDefaultSubobject<UVisemePlayerComponent>(TEXT("VisemePlayer"));
    VisemePlayer->TargetMesh = SkeletalMesh;
}

bool AVisemeDemoActor::PlayFromText(const FString& Text)
{
    if (!VisemePlayer) return false;

    // Ensure a usable dictionary is loaded (fallback to vits_native source dictionary)
    {
        int32 EntryCount=0, MaxTokenLen=0; bool bLoaded=false; FString PathLoaded;
        UVitsCustomBlueprintLibrary::GetChineseDictionaryStats(EntryCount, MaxTokenLen, bLoaded, PathLoaded);
        if (!bLoaded || EntryCount <= 0)
        {
            const FString DictDir = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("vits_native"), TEXT("Source"), TEXT("vits_native"), TEXT("dictionary"));
            const FString Dict1 = FPaths::Combine(DictDir, TEXT("dictionary.txt"));
            const FString Dict2 = FPaths::Combine(DictDir, TEXT("dictionary2.txt"));
            if (!UVitsCustomBlueprintLibrary::LoadChineseDictionaryFromPath(Dict1))
            {
                UVitsCustomBlueprintLibrary::LoadChineseDictionaryFromPath(Dict2);
            }
            UVitsCustomBlueprintLibrary::GetChineseDictionaryStats(EntryCount, MaxTokenLen, bLoaded, PathLoaded);
            UE_LOG(LogTemp, Log, TEXT("[vits_custom] After fallback, dict loaded=%d entries=%d path=%s"), bLoaded?1:0, EntryCount, *PathLoaded);
        }
    }

    // Generate token ids
    TArray<int64> Ids;
    if (!UVitsCustomBlueprintLibrary::TextToTokenIds(Text, Ids))
    {
        return false;
    }

    // Synthesize with timeline
    TArray<FTimedToken> Timeline;
    USoundWave* SW = UVitsCustomBlueprintLibrary::SynthesizeChineseFromIdsDetailed(
        Ids, LengthScale, NoiseScale, NoiseScaleW, SampleRate, Timeline);
    if (!SW) return false;

    // Build default mapping (Chinese)
    TMap<FString, EViseme> Map;
    UVitsCustomBlueprintLibrary::GetDefaultChineseTokenVisemeMap(Map);

    // Token → Viseme keys
    TArray<FVisemeKey> Keys;
    UVitsCustomBlueprintLibrary::BuildVisemeKeysFromTimedTokens(Timeline, Map, EViseme::SIL, Keys);

    // Play
    VisemePlayer->Play(SW, Keys, 0.f);
    return true;
}

bool AVisemeDemoActor::PlayVisemeTest(float DurationPerViseme, float Weight)
{
    if (!VisemePlayer) return false;
    if (!SkeletalMesh) return false;

    // Build a simple sequential timeline that cycles through mapped visemes
    TArray<FVisemeKey> Keys;
    float t = 0.f;
    // Prefer vowels then consonants for clearer shape demo
    TArray<EViseme> Order = { EViseme::AA, EViseme::E, EViseme::I, EViseme::O, EViseme::U,
                              EViseme::PP, EViseme::FF, EViseme::TH, EViseme::DD, EViseme::KK,
                              EViseme::CH, EViseme::SS, EViseme::NN, EViseme::RR };

    for (EViseme V : Order)
    {
        if (!VisemePlayer->VisemeToMorph.Contains(V)) continue; // only add mapped ones
        FVisemeKey K; K.Viseme = V; K.StartTime = t; K.Duration = FMath::Max(0.05f, DurationPerViseme); K.Weight = FMath::Clamp(Weight, 0.f, 1.f);
        Keys.Add(K);
        t += K.Duration;
    }

    if (Keys.Num() == 0) return false;

    VisemePlayer->Play(nullptr, Keys, 0.f); // no audio; purely drive morphs
    return true;
}

void AVisemeDemoActor::BeginPlay()
{
    Super::BeginPlay();

    if (!bAutoRunDemo || !VisemePlayer) return;

    if (bUseFullMapping) VisemePlayer->FillMappingMetaHumanFull(true);
    else VisemePlayer->FillMappingMetaHumanLite(true);

    VisemePlayer->SetSmoothingTime(DemoSmoothingTime);
    VisemePlayer->PreviewSingleViseme(EViseme::AA, FMath::Clamp(DemoPreviewWeight, 0.f, 1.f));

    FTimerHandle Handle;
    GetWorldTimerManager().SetTimer(Handle, this, &AVisemeDemoActor::FinishPreviewAndStartDemo, FMath::Max(0.05f, DemoPreviewTime), false);
}

void AVisemeDemoActor::FinishPreviewAndStartDemo()
{
    if (!VisemePlayer) return;
    VisemePlayer->PreviewSingleViseme(EViseme::AA, 0.0f);
    PlayVisemeTest(DemoDurationPerViseme, 1.0f);
}
