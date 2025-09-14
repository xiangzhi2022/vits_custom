#include "VisemePlayerComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/MorphTarget.h"
// #include "Animation/AnimInstance.h" // Curve write path disabled for UE 5.5 compatibility

void UVisemePlayerComponent::BeginPlay()
{
    Super::BeginPlay();
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    SetComponentTickEnabled(true);
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    SetComponentTickEnabled(true);
    if (bAutoFindMeshOnBeginPlay && !TargetMesh)
    {
        if (AActor* Owner = GetOwner())
        {
            TargetMesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
        }
    }
}

void UVisemePlayerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Stop();
    Super::EndPlay(EndPlayReason);
}

void UVisemePlayerComponent::Play(USoundWave* InSound, const TArray<FVisemeKey>& InKeys, float StartAtTime)
{
    Stop();
    Sound = InSound;
    Keys = InKeys;
    if (!GetWorld()) return;

    if (Sound)
    {
        const float EffectiveStart = StartAtTime + StartOffsetSec;
        AudioComp = UGameplayStatics::SpawnSound2D(GetWorld(), Sound, 1.f, 1.f, EffectiveStart);
    }
    StartWorldTime = GetWorld()->GetTimeSeconds() - (StartAtTime + StartOffsetSec);
    LastUpdateWorldTime = StartWorldTime;
    CurrentWeights.Empty();
    bPlaying = true;
    bPaused = false;
    PausedAtWorldTime = 0.0;
    OnStart.Broadcast();
}

void UVisemePlayerComponent::Stop()
{
    if (AudioComp)
    {
        AudioComp->Stop();
        AudioComp = nullptr;
    }
    if (bClearOnStop)
    {
        ClearAllMappedMorphs();
    }
    bPlaying = false;
    bPaused = false;
    OnStop.Broadcast();
}

void UVisemePlayerComponent::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!bPlaying || !GetWorld()) return;
    if (bPaused) return;

    const float Now = GetWorld()->GetTimeSeconds();
    const float Elapsed = FMath::Max(0.f, (float)((Now - StartWorldTime) * PlaybackRate));
    const float DeltaSec = FMath::Max(0.f, (float)(Now - LastUpdateWorldTime));
    ApplyWeightsAtTime(Elapsed, DeltaSec);
    LastUpdateWorldTime = Now;

    // Auto-stop if audio finished and beyond last key
    float LastEnd = 0.f;
    for (const FVisemeKey& K : Keys) LastEnd = FMath::Max(LastEnd, K.StartTime + K.Duration);
    if ((!AudioComp || !AudioComp->IsPlaying()) && Elapsed > LastEnd + 0.1f)
    {
        Stop();
    }

    // Debug logging
    if (bDebugLog && (Now - DebugLastLogWorldTime) >= DebugLogInterval)
    {
        DebugLastLogWorldTime = Now;
        FString S;
        bool First = true;
        for (const auto& Pair : VisemeToMorph)
        {
            const float* W = CurrentWeights.Find(Pair.Key);
            const float V = W ? *W : 0.f;
            S += (First ? TEXT("") : TEXT(", ")) + Pair.Value.ToString() + TEXT("=") + FString::Printf(TEXT("%.2f"), V);
            First = false;
        }
        UE_LOG(LogTemp, Verbose, TEXT("[Viseme] t=%.2f %s"), Elapsed, *S);
    }
}

bool UVisemePlayerComponent::ComputeDesiredAtTime(float TimeSec, TMap<EViseme, float>& OutDesired) const
{
    OutDesired.Reset();
    for (const auto& Pair : VisemeToMorph)
    {
        OutDesired.Add(Pair.Key, 0.f);
    }

    for (const FVisemeKey& K : Keys)
    {
        const float t0 = K.StartTime;
        const float t1 = K.StartTime + K.Duration;
        if (TimeSec < t0 || TimeSec > t1) continue;

        float w = K.Weight;
        // Simple fade in/out
        if (FadeInTime > 0.f) w *= FMath::Clamp((TimeSec - t0) / FadeInTime, 0.f, 1.f);
        if (FadeOutTime > 0.f) w *= FMath::Clamp((t1 - TimeSec) / FadeOutTime, 0.f, 1.f);

        float* Existing = OutDesired.Find(K.Viseme);
        if (Existing) *Existing = FMath::Max(*Existing, w);
        else OutDesired.Add(K.Viseme, w);
    }
    return true;
}

void UVisemePlayerComponent::ApplyWeightsAtTime(float TimeSec, float DeltaSec)
{
    if (!TargetMesh) return;
    // First compute desired weight per viseme at this time
    TMap<EViseme, float> Desired;
    ComputeDesiredAtTime(TimeSec, Desired);

    // Apply smoothing and global intensity, then write morphs
    bool bAnyChanged = false;
    for (const auto& Pair : VisemeToMorph)
    {
        const EViseme V = Pair.Key;
        const FName Morph = Pair.Value;
        const float* pW = Desired.Find(V);
        const float TargetW = pW ? *pW : 0.f;

        // Start from previous value
        float Prev = 0.f;
        if (const float* Existing = CurrentWeights.Find(V)) Prev = *Existing;

        float NewW = TargetW;
        if (SmoothingTime > 0.f && DeltaSec > 0.f)
        {
            const float Alpha = 1.f - FMath::Exp(-DeltaSec / SmoothingTime);
            NewW = FMath::Lerp(Prev, TargetW, FMath::Clamp(Alpha, 0.f, 1.f));
        }

        NewW = FMath::Clamp(NewW * GlobalIntensity, 0.f, 1.f);
        CurrentWeights.Add(V, NewW);
        // Write morph target if present
        TargetMesh->SetMorphTarget(Morph, NewW);

        // Note: Writing animation curves via UAnimInstance::SetCurveValue is not available in UE 5.5 public API here.
        // If needed, drive curves inside the AnimBP using a BlueprintReadWrite variable fed from these morph values.

        if (!FMath::IsNearlyEqual(NewW, Prev, 0.01f))
        {
            bAnyChanged = true;
        }
    }

    if (bAnyChanged)
    {
        OnVisemeChanged.Broadcast();
        // Optional: broadcast full state at interval
        if (bBroadcastVisemeState)
        {
            const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
            if (Now - (float)LastStateBroadcastWorldTime >= StateBroadcastInterval)
            {
                FVisemeStateSnapshot Snapshot;
                GetCurrentVisemeState(Snapshot.Items);
                OnVisemeStateUpdated.Broadcast(Snapshot);
                LastStateBroadcastWorldTime = Now;
            }
        }
    }
}

void UVisemePlayerComponent::ClearAllMappedMorphs()
{
    if (!TargetMesh) return;
    for (const auto& Pair : VisemeToMorph)
    {
        TargetMesh->SetMorphTarget(Pair.Value, 0.f);
    }
}

void UVisemePlayerComponent::GetCurrentVisemeState(TArray<FVisemeWeightState>& OutState) const
{
    OutState.Reset();
    for (const auto& Pair : VisemeToMorph)
    {
        const EViseme V = Pair.Key;
        const float* W = CurrentWeights.Find(V);
        FVisemeWeightState S;
        S.Viseme = V;
        S.Weight = W ? *W : 0.f;
        OutState.Add(S);
    }
}

void UVisemePlayerComponent::GetAvailableMorphTargets(TArray<FName>& OutNames) const
{
    OutNames.Reset();
    if (!TargetMesh) return;
    if (const USkeletalMesh* SkelMesh = TargetMesh->GetSkeletalMeshAsset())
    {
        const TArray<TObjectPtr<UMorphTarget>>& Morphs = SkelMesh->GetMorphTargets();
        OutNames.Reserve(Morphs.Num());
        for (const TObjectPtr<UMorphTarget>& M : Morphs)
        {
            if (M) OutNames.Add(M->GetFName());
        }
    }
}

void UVisemePlayerComponent::FillMappingMetaHumanLite(bool bClearExisting)
{
    if (bClearExisting) VisemeToMorph.Empty();
    // Minimal, clearly visible shapes commonly present on MetaHuman face rigs
    const TMap<EViseme, FName> Defaults = {
        { EViseme::AA, FName(TEXT("jawOpen")) },
        { EViseme::O,  FName(TEXT("mouthFunnel")) },
        { EViseme::U,  FName(TEXT("mouthPucker")) },
        { EViseme::PP, FName(TEXT("mouthPressLeft")) },
        { EViseme::TH, FName(TEXT("tongueOut")) },
        { EViseme::SS, FName(TEXT("mouthStretchRight")) }
    };

    // Only assign those morphs that actually exist on the mesh
    USkeletalMesh* SkelMesh = TargetMesh ? TargetMesh->GetSkeletalMeshAsset() : nullptr;
    for (const auto& Pair : Defaults)
    {
        const FName Morph = Pair.Value;
        bool bExists = true;
        if (SkelMesh)
        {
            bExists = (SkelMesh->FindMorphTarget(Morph) != nullptr);
        }
        if (bExists)
        {
            VisemeToMorph.Add(Pair.Key, Morph);
        }
    }
}

void UVisemePlayerComponent::PreviewSingleViseme(EViseme Viseme, float Weight)
{
    if (!TargetMesh) return;
    const FName* Morph = VisemeToMorph.Find(Viseme);
    if (!Morph) return;
    TargetMesh->SetMorphTarget(*Morph, FMath::Clamp(Weight, 0.f, 1.f));
}

void UVisemePlayerComponent::DumpMorphTargetsToLog() const
{
    TArray<FName> Names;
    GetAvailableMorphTargets(Names);
    FString Joined;
    for (int32 i = 0; i < Names.Num(); ++i)
    {
        Joined += Names[i].ToString();
        if (i + 1 < Names.Num()) Joined += TEXT(", ");
    }
    UE_LOG(LogTemp, Log, TEXT("[Viseme] TargetMesh=%s MorphTargets(%d): %s"),
        TargetMesh ? *TargetMesh->GetName() : TEXT("None"), Names.Num(), *Joined);
}

void UVisemePlayerComponent::FillMappingMetaHumanFull(bool bClearExisting)
{
    if (bClearExisting) VisemeToMorph.Empty();
    // Extended set of commonly-seen names on MetaHuman face rigs
    const TPair<EViseme, const TCHAR*> Candidates[] = {
        {EViseme::AA, TEXT("jawOpen")},
        {EViseme::AA, TEXT("mouthOpen")},
        {EViseme::O,  TEXT("mouthFunnel")},
        {EViseme::U,  TEXT("mouthPucker")},
        {EViseme::PP, TEXT("mouthPressLeft")},
        {EViseme::PP, TEXT("mouthClose")},
        {EViseme::SS, TEXT("mouthStretchRight")},
        {EViseme::SS, TEXT("mouthStretchLeft")},
        {EViseme::TH, TEXT("tongueOut")},
        {EViseme::E,  TEXT("mouthUpperUpLeft")},
        {EViseme::E,  TEXT("mouthUpperUpRight")},
        {EViseme::I,  TEXT("mouthSmileLeft")},
        {EViseme::I,  TEXT("mouthSmileRight")}
    };

    USkeletalMesh* SkelMesh = TargetMesh ? TargetMesh->GetSkeletalMeshAsset() : nullptr;
    auto HasMorph = [&](FName Name)->bool { return !SkelMesh || (SkelMesh->FindMorphTarget(Name) != nullptr); };

    // Only set first valid candidate per viseme to avoid overriding better picks
    TSet<EViseme> SetVisemes;
    for (const auto& C : Candidates)
    {
        if (SetVisemes.Contains(C.Key)) continue;
        const FName Morph(C.Value);
        if (HasMorph(Morph))
        {
            VisemeToMorph.Add(C.Key, Morph);
            SetVisemes.Add(C.Key);
        }
    }
}

void UVisemePlayerComponent::GetMissingMappedMorphs(TArray<EViseme>& OutVisemes, TArray<FName>& OutMorphNames) const
{
    OutVisemes.Reset();
    OutMorphNames.Reset();
    const USkeletalMesh* SkelMesh = TargetMesh ? TargetMesh->GetSkeletalMeshAsset() : nullptr;
    for (const auto& P : VisemeToMorph)
    {
        const bool bExists = !SkelMesh || (SkelMesh->FindMorphTarget(P.Value) != nullptr);
        if (!bExists)
        {
            OutVisemes.Add(P.Key);
            OutMorphNames.Add(P.Value);
        }
    }
}

void UVisemePlayerComponent::Pause()
{
    if (!bPlaying || bPaused) return;
    bPaused = true;
    if (GetWorld())
    {
        PausedAtWorldTime = GetWorld()->GetTimeSeconds();
    }
    if (AudioComp)
    {
        AudioComp->SetPaused(true);
    }
    OnPause.Broadcast();
}

void UVisemePlayerComponent::Resume()
{
    if (!bPlaying || !bPaused) return;
    bPaused = false;
    if (GetWorld())
    {
        const double Now = GetWorld()->GetTimeSeconds();
        const double PausedDuration = FMath::Max(0.0, Now - PausedAtWorldTime);
        // Shift the start time forward so elapsed time ignores the paused interval
        StartWorldTime += PausedDuration;
        LastUpdateWorldTime = Now;
    }
    if (AudioComp)
    {
        AudioComp->SetPaused(false);
    }
    OnResume.Broadcast();
}

void UVisemePlayerComponent::SetVisemeKeys(const TArray<FVisemeKey>& InKeys)
{
    Keys = InKeys;
}

void UVisemePlayerComponent::EvaluateWeightsAtTime(float TimeSec, TArray<FVisemeWeightState>& OutState) const
{
    TMap<EViseme, float> Desired;
    ComputeDesiredAtTime(TimeSec, Desired);
    OutState.Reset();
    for (const auto& Pair : VisemeToMorph)
    {
        FVisemeWeightState S;
        S.Viseme = Pair.Key;
        const float* pW = Desired.Find(Pair.Key);
        const float TargetW = pW ? *pW : 0.f;
        S.Weight = FMath::Clamp(TargetW * GlobalIntensity, 0.f, 1.f);
        OutState.Add(S);
    }
}

void UVisemePlayerComponent::SetIntensity(float InIntensity)
{
    GlobalIntensity = FMath::Clamp(InIntensity, 0.f, 2.f);
}

void UVisemePlayerComponent::SetPlaybackRate(float InPlaybackRate)
{
    PlaybackRate = FMath::Clamp(InPlaybackRate, 0.1f, 3.0f);
}

void UVisemePlayerComponent::SetSmoothingTime(float InSmoothingTime)
{
    SmoothingTime = FMath::Max(0.f, InSmoothingTime);
}

void UVisemePlayerComponent::SetStartOffset(float InStartOffset)
{
    StartOffsetSec = FMath::Max(0.f, InStartOffset);
}

void UVisemePlayerComponent::SetMapping(const TMap<EViseme, FName>& InMapping)
{
    VisemeToMorph = InMapping;
}
