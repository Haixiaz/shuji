#pragma once
// Hit-Testing & Navigation Enums for shuji-studio.exe v1.3.0 (<=500-line modular split)
#include <windows.h>
#include <d2d1_3.h>
#include <string>

namespace shuji {

enum class HitKind {
    None,
    CornerTL,
    CornerTR,
    CornerBL,
    CornerBR,
    EdgeLeft,
    EdgeRight,
    TopCmdRelay,
    TopCmdSplit,
    TopCmdXray,
    TopCmdGallery,
    WinMin,
    WinMax,
    WinClose,
    PinRail,
    LensPure,
    LensTab,
    ToggleCodex,
    WsToggleCollapse,
    WsCollapseAll,
    WsTitle,
    WsAdd,
    WsDelete,
    WsAttachConv,
    WsDropTarget,
    SeatRow,
    ThreadMove,
    ThreadUnlink,
    DagNode,
    DiffLine,
    DiffFileTab,
    AnnotSubmit,
    RevertToggle,
    ScrubStage,
    ShotPlayPause,
    ShotStepPrev,
    ShotStepNext,
    OpenLightbox,
    CutChoice,
    AskOption,
    DelegationRow,
    HandoffBand,
    ComposerFloor,
    ComposerSend,
    IntentItem,
    RemoveAnnot,
    DecisionRevert,
    PureCanvasBg,
    SplitThreadSwitch,
    SplitThreadPick,
    SplitClose,
    ScrollbarTrack,
    ConvPickerClose,
    ConvPickerFilter,
    LightboxClose,
    LightboxPrev,
    LightboxNext,
    LightboxZoomIn,
    LightboxZoomOut,
    LightboxReset,
    LightboxOpenFolder,
    LightboxStage,
    PluginToggle,
    PluginSyncAll,
    PluginOpenDir,
    ExecProgressToggle,
    OpenPathExplorer,
    ViewModeSwitch,
    SeaStar,
    OrbitNode,
    ConvPickerToggle,
    ConvPickerSelectAll,
    ConvPickerClear,
    ConvPickerTargetWs,
    ConvPickerBatchBind,
    ConvPickerLater,
    MinimapTick,
    OpenCli,
    OpenRepoDir,
    ToggleRightLens,
    MsgExpandToggle,
    DiffExpandToggle,
    ComposerAttach,
    ComposerModelCycle,
    ComposerModeCycle,
    CopyMsg,
    QuoteMsg,
    ConPtyProbe,
    // v1.2.0 Inline High-Risk Approval Card (Image 1)
    ApprovalChoice1,
    ApprovalChoice2,
    ApprovalSkip,
    ApprovalSubmit,
    // v1.2.0 Bottom-Left Account Capsule & Floating Account Switcher Popover (Images 3, 4, 6)
    AccountCapsuleToggle,
    AccountPopoverBackdrop,
    AccountPopoverBody,
    AccountFilterTab,
    AccountSwitchCard,
    AccountRemoveSlot,
    AccountRefreshNow,
    AccountSnapshotAdd,
    AccountToggleTide,
    AccountFocusAgyHost,
    ConPtyKill,
    ConPtySendInput,
    // v1.2.0 Flagship Two-Column Settings Center Modal (Images 5, 7)
    OpenSettingsModal,
    SettingsBackdrop,
    SettingsModalBody,
    SettingsClose,
    SettingsSearchBox,
    SettingsSearchClear,
    SettingsNavTab,
    SettingsSetSegment,
    SettingsToggleBool,
    SettingsEditProfileField,
    SettingsCommitProfileField,
    SettingsAddAccountPlatform,
    SettingsAddAccountInput,
    SettingsAddAccountSubmit,
    SettingsActionBtn,
    // v1.2.1 Star-Orbit Causal Topology & Full-Spectrum Review Triage Workbench
    ReviewTriageTab,
    ReviewCardToggle,
    ReviewNoteInput,
    ReviewQuickChip,
    ReviewActionDecide,
    ReviewJumpThread,
    ReviewPreviewMedia,
    ReviewOpenFolder,
    // v1.3.2 New Role Seat Modal & Interactive ConPTY Terminal Bar
    NewSeatOpen,
    NewSeatClose,
    NewSeatBackdrop,
    NewSeatBody,
    NewSeatPlatform,
    NewSeatPreset,
    NewSeatNameInput,
    NewSeatPromptInput,
    NewSeatSubmit,
    ConPtyInputBox,
    ConPtyExecSubmit,
    // v1.4.0 Dual-Section Collab Rooms, Blocker Alerts, Best-of-3 Composer & Pulse Timeline
    LeftSectionSwitch,
    RoomGroupToggle,
    CollabRoomRow,
    CollabRoomArchive,
    BlockerJumpRoom,
    NewRoomOpen,
    NewRoomClose,
    NewRoomBody,
    NewRoomKindToggle,
    NewRoomTitleInput,
    NewRoomTopicInput,
    NewRoomMemberToggle,
    NewRoomSubmit,
    RemoveQuoteChip,
    RemoveAttachmentChip,
    ComposerSendModeToggle,
    PulseRefresh,
    PulseFilterSeat,
    SaveVaultAnchor,
    KbFlashcardNav,
    KbExpandNode,
    KbResolveConflict,
    KbToggleSuperseded,
    KbQuickDropInput,
    KbQuickDropSubmit
};

struct TurnAnchor {
    float y = 0.0f;
    float h = 40.0f;
    bool is_user = false;
    std::string preview;
    std::string time;
};

enum ViewMode : int {
    kViewSea = 0,
    kViewStage = 1,
    kViewOrbit = 2
};

struct HitRect {
    D2D1_RECT_F rect{};
    HitKind kind = HitKind::None;
    std::string str_arg;
    int int_arg = 0;
    bool is_ibeam = false;
    bool is_ew = false;
};

} // namespace shuji
