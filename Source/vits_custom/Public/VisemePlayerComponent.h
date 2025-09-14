// Minimal viseme playback component to drive Morph Targets from FVisemeKey timeline
#pragma once

#include "Components/ActorComponent.h"
#include "VitsTypes.h"
#include "VisemePlayerComponent.generated.h"
USTRUCT(BlueprintType)
struct FVisemeWeightState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    EViseme Viseme = EViseme::SIL;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    float Weight = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVisemePlaybackSimple);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVisemeChanged);

// Wrapper for broadcasting arrays through dynamic multicast delegates (UHT-friendly)
USTRUCT(BlueprintType)
struct FVisemeStateSnapshot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    TArray<FVisemeWeightState> Items;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVisemeStateUpdated, const FVisemeStateSnapshot&, State);

class USkeletalMeshComponent;
class UAudioComponent;
class USoundWave;

UCLASS(ClassGroup=(Audio), meta=(BlueprintSpawnableComponent))
class UVisemePlayerComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    USkeletalMeshComponent* TargetMesh = nullptr;

    // Mapping from enum viseme to morph target name on the mesh
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    TMap<EViseme, FName> VisemeToMorph;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    float FadeInTime = 0.02f; // seconds

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    float FadeOutTime = 0.04f; // seconds

    // If true, clears all mapped morph targets on Stop()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    bool bClearOnStop = true;

    // Optional exponential smoothing time (seconds). 0 to disable
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    float SmoothingTime = 0.0f;

    // Global scalar applied to all outgoing morph weights
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme", meta=(ClampMin="0.0", ClampMax="2.0"))
    float GlobalIntensity = 1.0f;

    // Playback rate multiplier (1.0 = real time)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme", meta=(ClampMin="0.1", ClampMax="3.0"))
    float PlaybackRate = 1.0f;

    // Optional start offset applied when calling Play()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    float StartOffsetSec = 0.0f;

    // Try to auto-find a USkeletalMeshComponent on owner at BeginPlay if not set
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme")
    bool bAutoFindMeshOnBeginPlay = true;

    // Broadcast when playback starts/stops
    UPROPERTY(BlueprintAssignable, Category="Viseme|Events")
    FOnVisemePlaybackSimple OnStart;

    UPROPERTY(BlueprintAssignable, Category="Viseme|Events")
    FOnVisemePlaybackSimple OnStop;

    // Broadcast when playback is paused/resumed
    UPROPERTY(BlueprintAssignable, Category="Viseme|Events")
    FOnVisemePlaybackSimple OnPause;

    UPROPERTY(BlueprintAssignable, Category="Viseme|Events")
    FOnVisemePlaybackSimple OnResume;

    // Broadcast when current viseme weights change (per tick when changed)
    UPROPERTY(BlueprintAssignable, Category="Viseme|Events")
    FOnVisemeChanged OnVisemeChanged;

    // Optional: broadcast current viseme weights periodically
    UPROPERTY(BlueprintAssignable, Category="Viseme|Events")
    FOnVisemeStateUpdated OnVisemeStateUpdated;

    // Playback API
    UFUNCTION(BlueprintCallable, Category="Viseme")
    void Play(USoundWave* InSound, const TArray<FVisemeKey>& InKeys, float StartAtTime = 0.f);

    UFUNCTION(BlueprintCallable, Category="Viseme")
    void Stop();

    UFUNCTION(BlueprintPure, Category="Viseme")
    bool IsPlaying() const { return bPlaying; }

    UFUNCTION(BlueprintCallable, Category="Viseme")
    void Pause();

    UFUNCTION(BlueprintCallable, Category="Viseme")
    void Resume();

    UFUNCTION(BlueprintPure, Category="Viseme")
    bool IsPaused() const { return bPaused; }

    // Current viseme weights snapshot (for UI/debug)
    UFUNCTION(BlueprintPure, Category="Viseme")
    void GetCurrentVisemeState(TArray<FVisemeWeightState>& OutState) const;

    // Tools: list morph targets on the target mesh for quick mapping
    UFUNCTION(BlueprintPure, CallInEditor, Category="Viseme|Tools")
    void GetAvailableMorphTargets(TArray<FName>& OutNames) const;

    // Tools: fill a minimal MetaHuman-friendly mapping (only common, clearly visible shapes)
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Viseme|Tools")
    void FillMappingMetaHumanLite(bool bClearExisting = true);

    // Tools: preview a single viseme weight immediately (ignores timeline)
    UFUNCTION(BlueprintCallable, Category="Viseme|Tools")
    void PreviewSingleViseme(EViseme Viseme, float Weight);

    // Tools: print all morph target names to log for quick inspection
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Viseme|Tools")
    void DumpMorphTargetsToLog() const;

    // Tools: provide a broader MetaHuman mapping (try many common names; only assigns those that exist)
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Viseme|Tools")
    void FillMappingMetaHumanFull(bool bClearExisting = true);

    // Tools: list mapped visemes whose morph target is missing on TargetMesh
    UFUNCTION(BlueprintPure, Category="Viseme|Tools")
    void GetMissingMappedMorphs(TArray<EViseme>& OutVisemes, TArray<FName>& OutMorphNames) const;

    // Debug/verification helpers
    UFUNCTION(BlueprintCallable, Category="Viseme|Debug")
    void SetVisemeKeys(const TArray<FVisemeKey>& InKeys);

    // Evaluate weights at arbitrary time without ticking/applying smoothing.
    // Uses current Keys/VisemeToMorph, applies fade in/out and GlobalIntensity.
    UFUNCTION(BlueprintPure, Category="Viseme|Debug")
    void EvaluateWeightsAtTime(float TimeSec, TArray<FVisemeWeightState>& OutState) const;

    // Runtime tuning
    UFUNCTION(BlueprintCallable, Category="Viseme|Tuning")
    void SetIntensity(float InIntensity);

    UFUNCTION(BlueprintCallable, Category="Viseme|Tuning")
    void SetPlaybackRate(float InPlaybackRate);

    UFUNCTION(BlueprintCallable, Category="Viseme|Tuning")
    void SetSmoothingTime(float InSmoothingTime);

    UFUNCTION(BlueprintCallable, Category="Viseme|Tuning")
    void SetStartOffset(float InStartOffset);

    UFUNCTION(BlueprintCallable, Category="Viseme|Tuning")
    void SetMapping(const TMap<EViseme, FName>& InMapping);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    // Active playback state
    UPROPERTY(Transient)
    UAudioComponent* AudioComp = nullptr;

    UPROPERTY(Transient)
    USoundWave* Sound = nullptr;

    TArray<FVisemeKey> Keys;
    double StartWorldTime = 0.0; // when playback started
    bool bPlaying = false;
    double LastUpdateWorldTime = 0.0;
    bool bPaused = false;
    double PausedAtWorldTime = 0.0; // world time when pause was invoked

    // Smoothed weights across ticks
    TMap<EViseme, float> CurrentWeights;

    void ApplyWeightsAtTime(float TimeSec, float DeltaSec);
    void ClearAllMappedMorphs();
    bool ComputeDesiredAtTime(float TimeSec, TMap<EViseme, float>& OutDesired) const;

    

    // Debug logging (lightweight)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme|Debug", meta=(AllowPrivateAccess="true"))
    bool bDebugLog = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme|Debug", meta=(ClampMin="0.05", ClampMax="2.0", AllowPrivateAccess="true"))
    float DebugLogInterval = 0.2f;

    double DebugLastLogWorldTime = 0.0;

    // Also write Animation Curves with the same names as morphs (MetaHuman face rigs use ARKit curves)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme", meta=(AllowPrivateAccess="true"))
    bool bUseAnimCurves = true;

    // Optional state broadcast controls
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme|Events", meta=(AllowPrivateAccess="true"))
    bool bBroadcastVisemeState = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Viseme|Events", meta=(ClampMin="0.05", ClampMax="2.0", AllowPrivateAccess="true"))
    float StateBroadcastInterval = 0.2f;

    double LastStateBroadcastWorldTime = 0.0;
};
