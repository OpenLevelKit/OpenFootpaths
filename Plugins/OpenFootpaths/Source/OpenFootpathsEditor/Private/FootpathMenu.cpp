#include "OpenFootpathsToolset.h"

#include "DrawDebugHelpers.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Framework/Notifications/NotificationManager.h"
#include "ToolMenus.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "OpenFootpaths"
namespace
{
void NotifyPath(const FString& Message)
{
    FNotificationInfo Info(FText::FromString(Message));
    Info.ExpireDuration = 5.f;
    FSlateNotificationManager::Get().AddNotification(Info);
}
}

void UOpenFootpathsToolset::RegisterMenus()
{
    FToolMenuOwnerScoped Owner(this);
    auto* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
    auto& Section = Menu->FindOrAddSection("OpenFootpaths", LOCTEXT("Section", "OpenFootpaths"));
    const auto Add = [&](FName Name, FText Label, FText Help, void (UOpenFootpathsToolset::*Callback)())
    {
        Section.AddMenuEntry(Name, Label, Help, FSlateIcon(), FUIAction(FExecuteAction::CreateUObject(this, Callback)));
    };
    Add("CaptureFootpath", LOCTEXT("Capture", "Capture walked path"),
        LOCTEXT("CaptureTip", "Capture the selected field's route between its start and end widgets, including during Play."),
        &UOpenFootpathsToolset::CaptureSuggested);
    Add("PreviewFootpath", LOCTEXT("Preview", "Preview captured path"),
        LOCTEXT("PreviewTip", "Draw the last route for 10 seconds without adding actors."),
        &UOpenFootpathsToolset::DrawPreview);
    Add("KeepFootpath", LOCTEXT("Keep", "Keep path as editable spline"),
        LOCTEXT("KeepTip", "After Stop, create one editable spline in the original level. Undo removes it."),
        &UOpenFootpathsToolset::KeepReviewed);
    Add("DiscardFootpath", LOCTEXT("Discard", "Discard captured path"),
        LOCTEXT("DiscardTip", "Forget the captured grid and route without adding actors."),
        &UOpenFootpathsToolset::DiscardReviewed);
}

void UOpenFootpathsToolset::CaptureSuggested()
{
    auto Fields = ListFootpaths();
    if (Fields.Num() > 1)
    {
        UWorld* World = ActiveWorld();
        TSet<FString> Selected;
        for (TActorIterator<AOpenFootpathField> It(World); It; ++It)
            if (It->IsSelected()) Selected.Add(It->GetName());
        Fields.RemoveAll([&](const auto& F) { return !Selected.Contains(F.Id); });
    }
    if (Fields.Num() != 1)
    {
        NotifyPath(TEXT("Select one Open Footpath Field in the active world."));
        return;
    }
    const auto& F = Fields[0];
    const auto R = CaptureFootpath(F.Id, F.Start, F.End, F.MinimumTrips);
    if (!R.Error.IsEmpty()) NotifyPath(R.Error);
    else DrawPreview();
}

void UOpenFootpathsToolset::DrawPreview()
{
    const auto R = GetFootpathCapture();
    if (!R.Error.IsEmpty()) { NotifyPath(R.Error); return; }
    UWorld* World = ActiveWorld();
    const FVector Up(0, 0, 15);
    for (int32 I = 1; I < R.Points.Num(); ++I)
        DrawDebugLine(World, R.Points[I - 1] + Up, R.Points[I] + Up, FColor::Cyan, false, 10, 1, 3);
    GEditor->RedrawLevelEditingViewports();
    NotifyPath(FString::Printf(TEXT("Captured %d knots. After Stop, choose Tools > Keep path as editable spline."), R.Points.Num()));
}

void UOpenFootpathsToolset::KeepReviewed()
{
    const auto R = KeepFootpath(Review.CaptureId);
    NotifyPath(R.Error.IsEmpty() ? FString(TEXT("Added Walked Path. Undo removes it. The level is unsaved.")) : R.Error);
}

void UOpenFootpathsToolset::DiscardReviewed()
{
    const auto R = DiscardFootpath(Review.CaptureId);
    NotifyPath(R.Error.IsEmpty() ? FString(TEXT("Discarded the captured grid and route.")) : R.Error);
}
#undef LOCTEXT_NAMESPACE
