#ifndef OT_GAME_H
#define OT_GAME_H

/* Macintosh CD game. Procedure and field names are reconstructed.
   Declarations are grouped by code segment. The Segment Manager
   loads a whole segment when its first entry is called. */
#include "game_state.h"

/* Toolbox and assembly entry points. The two string routines use
   the Pascal calling convention. */
pascal void GetIndString(Str255 text, short list, short index);
pascal void CopyString(const unsigned char *source, unsigned char *destination);
pascal void NumToString(long number, Str255 text);
pascal void EditString(Str255 text, unsigned char start, unsigned char length,
                       ConstStr255Param replacement);
pascal void StringToNum(ConstStr255Param text, long *number);
pascal void ClearBackground(Rect *clip);
pascal void TransferBits(BitMap *, BitMap *, Rect *, Rect *, short, RgnHandle);
pascal void MaskRows(Ptr, Ptr, short, short, short, short);
pascal void CopyRows(Ptr, Ptr, short, short, short, short);
/* The Main segment supplies the unsigned bit extractor, fixed-
   width run decoder and palette decoder used by the other modes. */
pascal void UnpackFields(const unsigned char *input, unsigned char *output,
                         unsigned short lastIndex, unsigned short bits);
pascal unsigned short UnpackRuns(const unsigned char *input, unsigned char *output,
                                 unsigned short count, unsigned short run,
                                 unsigned short previous);
pascal unsigned short ExpandPaletteIndices(const unsigned char *input,
                                          unsigned char *output, unsigned short count,
                                          unsigned short bits, const unsigned char *palette);
pascal OSErr FindFolder(short volume, OSType type, Boolean create, short *foundVolume, long *directory);
void ConfigCompletion(void);
pascal void ModelRetrace(void);
pascal void PacketRetrace(void);

/* Main */
void FrameButton(ControlHandle button);
pascal void FrameDialogItem(DialogPtr dialog, short item);
void CautionMessage(Str255 text);
void CenterDialog(DialogPtr dialog);
short ShowCenteredDialog(short number);
void CenterDialogBounds(Rect *bounds);
Boolean DialogKey(DialogPtr dialog, EventRecord *event, short *item);
short ControlSelected(DialogPtr dialog, short item);
Handle DialogItem(DialogPtr dialog, short item);
void DialogBounds(DialogPtr dialog, short item, Rect *bounds);
void ShowNote(Str255 text);
void SetItemValue(DialogPtr dialog, short item, short state);
void SelectRadioButton(DialogPtr dialog, short first, short last, short selected);
Point RectSize(const Rect *bounds);
void ShowWarning(Str255 text);
void BroadcastTrailAction(unsigned char action, unsigned char detail);
void PrepareAlert(Str255 text);
short GameRandom(short limit);
short FillWagonList(ListHandle list, short flags, short *slots);
void EndSession(void);
void SetDefaultButton(DialogPtr dialog, short button, short frame);
void FormatAmount(long value, Str255 text);
void FormatMoney(long cents, Str255 text);
void LeaderName(Str255 text, unsigned char slot);
DialogPtr OpenDialog(short number);
short CountFlags(const Model *model, short slot,
                 unsigned char mask, unsigned char extraMask);
pascal void AppendString(ConstStr255Param suffix, Str255 text);
pascal Boolean SameString(ConstStr255Param first, ConstStr255Param second);
pascal short FindString(ConstStr255Param pattern, ConstStr255Param text);
pascal Boolean ReplaceString(ConstStr255Param key, Str255 text, ConstStr255Param value);
pascal void InsertString(ConstStr255Param value, Str255 text, unsigned char position);
pascal void TrimSpaces(Str255 text);
short ResolveFile(FSSpec *spec);
Boolean OpenOffscreenPort(OffscreenPort *surface, Rect *bounds, short flags);
void CloseOffscreenPort(OffscreenPort *surface);
short StartupAlert(short number, short iconID, Ptr message);
DialogPtr OpenStartupDialog(short number, short frame);
Handle AllocateHandle(Size size, short flags);
void ClearHandle(Handle *handle);
void FillHandle(Handle data, unsigned char value);
pascal Boolean FilterDialogKeys(DialogPtr dialog, EventRecord *event, short *item);
void WindowDevice(WindowPtr window, unsigned char *depth, Boolean *color, GDHandle *device);
void ClearPointer(Ptr *pointer);
Ptr AllocatePointer(Size size, short flags);
Handle NewGameHandle(Size size, short flags);
void FillBytes(Ptr bytes, long size, unsigned char value);
GDHandle ScreenForRect(const Rect *bounds);
void ScreenDepth(GDHandle device, unsigned char *depth, Boolean *color);
long RectArea(const Rect *bounds);
void CheckConfigTimeout(void);
void main(void);
void ActivateTrail(WindowPtr window, Boolean active);
void ServiceIdle(void);
void ProcessEvents(void);
void EventLoop(void);
void QuitApplication(void);
void RetainErrorResources(void);
pascal long ReleaseReserve(Size requested);
void AppendNumber(short number, Str255 text);
Boolean LookupError(ConstStr255Param code, Str255 text);
void ReportError(short code, const unsigned char *routine);
void ReportFileError(short code, Boolean fatal);
void PktAddFilter(unsigned char kind, void (*receive)(Ptr));
void ResetHandlers(void);
void SetSessionValue(long value);
short CountAvailablePackets(void);
void RemoveHandler(unsigned char kind);
long SendMessage(unsigned char kind, unsigned char recipient, short route,
                 void *data, short length, Boolean flag);
void StopPackets(void);
Packet *ReservePacket(void);
void DispatchMessages(VBLTask *task);
long QueueMessage(unsigned char kind, unsigned char recipient, Ptr data,
                  short length, unsigned char flags, short route);
void DrainMessages(void);
void LoadControlImages(void);
void ReleaseControlImages(void);
unsigned long CustomControl(ItemHandle item, ItemEvent *event);
void SetButtonIcon(ItemHandle item, short index, short iconID, Boolean draw);
void IconBounds(ItemHandle item, Rect *bounds);
short CountLines(ConstStr255Param text);
short PreviousLine(ConstStr255Param text, short *end);
void LoadButtonIcon(IconInfoHandle info);
void ReleaseIcons(IconInfoHandle item);
void SetIconText(IconInfoHandle item, ConstStr255Param text);
Boolean TrackButtonIcon(ItemHandle item);
void DrawButtonIcon(ItemHandle item, unsigned char state);
void DrawButtonText(ItemHandle item);
void DrawIconButton(ItemHandle item, Boolean icon, Boolean text);
unsigned long RestDialog(ItemHandle item, ItemEvent *event);
unsigned long InvalidRestDays(ItemHandle item, ItemEvent *event);
void RequestRest(long action, long days);
void SendRestDays(unsigned char days);
pascal void FinishCommand(SndChannelPtr channel, SndCommand command);
long SoundHeaderOffset(Handle sound);
void StopEffect(void);
OSErr NextEffectCommand(void);
void PlayEffect(short id);
void StartEffect(short id);
OSErr QueueCompletion(void);
void ServiceSound(void);
void PlayResourceEffect(short id);
void CloseSoundChannel(void);
void UnlockEffectResource(void);
void EndDialogInteraction(void);
Boolean EffectBusy(void);
unsigned long NoTollMoney(ItemHandle item, ItemEvent *event);
unsigned long ContinueAction(ItemHandle item, ItemEvent *event);
void SendRoute(unsigned char route);
void ResumeTravel(long action, long detail);
unsigned long ChooseRoute(ItemHandle item, ItemEvent *event);
unsigned long TravelBlocked(ItemHandle item, ItemEvent *event);
unsigned long TimeOutAction(ItemHandle item, ItemEvent *event);
void PauseTravel(long action, long detail);
unsigned long ShowTrail(ItemHandle item, ItemEvent *event);
unsigned long TrailAnimation(ItemHandle item, ItemEvent *event);
void ReadTrailColors(void);
Boolean UpdateTrailColors(void);
void ScrollTrailGround(SpriteState *sprite);
void ScrollTrailSky(SpriteState *sprite);
void AnimateTrailWagon(SpriteState *sprite);
void AdvanceLandmark(SpriteState *sprite);

/* About */
void AboutDialog(short modifiers);
pascal Boolean FilterAboutDialog(DialogPtr dialog, EventRecord *event, short *item);
short PrepareCredits(void);
void DrawAboutDialog(DialogPtr dialog);
void DrawCreditPanel(DialogPtr dialog);
void DrawKilobytes(long bytes, short x, short y);
void DrawSystemLabel(short x, short *y, short index, short height, short gap);
void DrawSystemInfo(void);
void SaveRegistration(Registration **registration);
void DecodeAboutString(Str255 text);
void EncodeAboutString(Str255 text);
pascal void AboutCaption(DialogPtr dialog, short item);
void SetAboutRegistration(DialogPtr dialog);
void SetupDialog(DialogPtr dialog);

/* Init */
void ShowSplash(void);
void CloseSplash(void);
void CancelStartup(void);
void PersonalizeDialog(Str255 serial);
pascal Boolean FilterNameField(DialogPtr dialog, EventRecord *event, short *item);
void Personalize(void);
static void RegistrationResponse(ConstStr255Param challenge, Str255 text);
unsigned long ParseHex(ConstStr255Param text);
void FormatHex(long value, Str255 text);
Boolean ValidateResponse(ConstStr255Param challenge, ConstStr255Param entered);
void UnlockDialog(void);
pascal Boolean FilterUnlockDialog(DialogPtr dialog, EventRecord *event, short *item);
void ConfigInit(void);
Boolean CheckConfiguration(void);
void InitializeApplication(void);
void InitializeToolbox(void);
void InstallMenus(void);
void AllocateModels(void);
void AllocateWindow(void);
void OpenStartupFiles(void);
void CheckColorFiles(void);
void OpenDataFiles(void);
void StartPackets(void);
Boolean HasGestalt(void);
TrapType TrapTypeFor(short trap);
Boolean TrapAvailable(short number);
void MECCStartUp(void);
void InitMessagePanel(void);
void ModelInit(void);
short PktInit(void);
void InitSound(void);
CodeEntry *CheckCodeResources(CodeEntry *entry, short count, short *error);
ResourceCount *CheckResourceCount(ResourceCount *entry, short expected, short *error);
unsigned short CodeChecksum(Handle code);
short CountFileResources(void);
short CheckStartupResources(void);
short ReportStartupError(short error);

/* Main2 */
void CyclePictureColors(void);
void SaveGameColors(void);
unsigned long TrailDialog(ItemHandle item, ItemEvent *event);
unsigned long PageIndex(ItemHandle item, ItemEvent *event);
unsigned long DrawPageNumber(ItemHandle item, ItemEvent *event);
unsigned long DrawPageText(ItemHandle item, ItemEvent *event);
unsigned long DrawPageTitle(ItemHandle item, ItemEvent *event);
void ChoosePage(void);
void GetWordString(short id, short index, Handle *text, short *length);
void OpenGuidePage(short page);
unsigned long NoticeAction(ItemHandle item, ItemEvent *event);
unsigned long DeathAction(ItemHandle item, ItemEvent *event);
void ShowEventPicture(long base, long alternate, const EventChoice *choice);
unsigned long EventPicture(ItemHandle item, ItemEvent *event);
void GetCornerRect(ItemHandle item, Rect *rect);
unsigned long DrawEventPicture(ItemHandle item, ItemEvent *event);
void ExitGame(void);
void ExportTrailLog(void);
void ClearTransfer(void);
void RestoreJourney(void);
Boolean RequestQuit(void);
void CancelRestore(void);
void ConfirmExit(long state, long message);
unsigned long SaveBeforeExit(ItemHandle item, ItemEvent *event);
unsigned long SaveBeforeQuit(ItemHandle item, ItemEvent *event);
void ConfirmQuit(long state, long message);
unsigned long SaveAfterTravel(ItemHandle item, ItemEvent *event);
void ResumeJourney(void);
void PrepareRestore(void);
short FillRestoreList(ListHandle list, unsigned char *slots, short *selection);
unsigned long ChooseRestoredWagon(ItemHandle item, ItemEvent *event);
short InsertScore(long score, Str255 text);
void SaveScores(void);
void ReadScores(short train);
short FindScore(ConstStr255Param name, long score);
void GetScore(short index, long *score, Str255 name);
short ScoreCount(void);
void OpenScoreFile(short train);
void DeleteScore(short rank);
void RemoveScore(ConstStr255Param name, long score);
short QualifyingRank(long score);
short CompareNames(ConstStr255Param left, ConstStr255Param right);
void LoadMain2Segment(void);
unsigned long ChoosePace(ItemHandle item, ItemEvent *event);
unsigned long SamePace(ItemHandle item, ItemEvent *event);
unsigned long PaceHelp(ItemHandle item, ItemEvent *event);
void ChangePace(long action, long pace);
void FinishRafting(void);
unsigned long ChooseRations(ItemHandle item, ItemEvent *event);
unsigned long SameRations(ItemHandle item, ItemEvent *event);
unsigned long RationsHelp(ItemHandle item, ItemEvent *event);
void ChangeRations(unsigned char rations);
unsigned long EndCrossing(ItemHandle item, ItemEvent *event);
void DrawStatusHeading(ConstStr255Param text, short baseline, short width);
void DrawAmount(ConstStr255Param text, short left, short baseline);
void DrawStatusLabel(short index, short baseline);
unsigned long ShowStatus(ItemHandle item, ItemEvent *event);
void DrawStatus(ItemHandle item, Boolean full);
unsigned long MonitorStatus(ItemHandle item, ItemEvent *event);
unsigned long DrawThermometer(ItemHandle item, ItemEvent *event);
void DrawOccupation(ItemHandle item);
unsigned long ShowOccupation(ItemHandle item, ItemEvent *event);
void DrawPartyHealth(ItemHandle item);
unsigned long ShowPartyHealth(ItemHandle item, ItemEvent *event);
unsigned long WagonStatus(ItemHandle item, ItemEvent *event);
void DrawSupplies(ItemHandle item);
unsigned long ShowSupplies(ItemHandle item, ItemEvent *event);
unsigned long TalkToTraveler(ItemHandle item, ItemEvent *event);
void BeginTalk(void);
unsigned long TalkOptions(ItemHandle item, ItemEvent *event);
unsigned long TalkToWagon(ItemHandle item, ItemEvent *event);
unsigned long WriteToWagons(ItemHandle item, ItemEvent *event);
void SetupTrade(void);
void BeginTrade(void);
unsigned long TradeRefused(ItemHandle item, ItemEvent *event);
unsigned long TradeAction(ItemHandle item, ItemEvent *event);
unsigned long RequestTrade(ItemHandle item, ItemEvent *event);

/* Attract */
unsigned long LegendsDialog(ItemHandle item, ItemEvent *event);
unsigned long DrawLegends(ItemHandle item, ItemEvent *event);
void InitLegends(ItemHandle item);
unsigned long TitleDialog(ItemHandle item, ItemEvent *event);
unsigned long TitlePicture(ItemHandle item, ItemEvent *event);

/* Animator */
void InitAnimator(Animator *animator, const Rect *bounds, short purgeable,
                  short depth, GDHandle device);
void ResetSurface(Animator *animator, short depth, GDHandle device);
void StepAnimator(Animator *animator, const Rect *area, Boolean advance, Boolean paint);
void CloseAnimator(Animator *animator);
short OpenSurface(Animator *animator, short depth, GDHandle device);
void CloseSurface(Animator *animator);
void LockSurface(Animator *animator);
void UnlockSurface(Animator *animator);
SpriteState *NewSprite(void);
SpriteState *AppendSprite(Animator *animator, SpriteState *sprite);
SpriteState *InsertSprite(Animator *animator, SpriteState *sprite, short index);
void UnlinkSprite(Animator *animator, SpriteState *sprite);
void DisposeSprite(Animator *animator, SpriteState *sprite);
SpriteState *CreateSprite(Animator *animator, short scriptID, short index,
                          SpriteFrame *images, SpriteFrame *masks, short count,
                          short transferMode);
void SetFrameRange(SpriteState *sprite, short first, short current, short last,
                   void (*frameProc)(SpriteState *));
void SetSpriteBounds(SpriteState *sprite);
void ReleaseFrames(SpriteFrame *frames, short count);
pascal Boolean MonochromeIndex(RGBColor *color, long *index);
void MakeMask(SpriteFrame *frame, SpriteFrame *mask);
void ShiftSprite(SpriteState *sprite, short ticks, short dx, short dy);
void MoveSprite(SpriteState *sprite);
void SetSpriteFrame(SpriteState *sprite, short frame);
void ShowSprite(SpriteState *sprite);
void HideSprite(SpriteState *sprite);
void Scriptor(Animator *animator, SpriteState *sprite);
PixMapHandle SurfaceMap(GWorldPtr world);
void DrawSprites(Animator *animator, SpriteState *changed, const Rect *area,
                 Boolean drawCurrent);
void EncloseRects(const Rect *a, const Rect *b, Rect *result);
Boolean RectsTouch(const Rect *a, const Rect *b);
void MaskPixels(PixMapPtr source, BitMap *mask, PixMapPtr target, Rect *from,
                Rect *maskRect, Rect *to, Rect *clip);
void CopyPixels(PixMapPtr source, PixMapPtr target, Rect *from, Rect *to,
                short mode, RgnHandle mask, Rect *clip);
void LoadAnimatorSegment(void);

/* Main3 */
void VisitStore(void);
unsigned long StoreUnavailable(ItemHandle item, ItemEvent *event);
short SaveJourney(void);
short LoadJourney(void);
pascal Boolean ExcludeFile(ParmBlkPtr file);
void CloseGameFile(void);
short WriteSavedGame(void);
short OpenGameFile(void);
short ReadGameData(void);
short WriteGameData(void);
void GameWriteError(short error);
Boolean ChooseSavedGame(StandardFileReply *reply);
Boolean ChooseSaveName(StandardFileReply *reply);
void GetFileLocation(SFReply *oldReply, StandardFileReply *reply);
void HuntRequest(void);
unsigned long HuntResults(ItemHandle item, ItemEvent *event);
unsigned long DrawHuntResults(ItemHandle item, ItemEvent *event);
unsigned long HuntBadWeather(ItemHandle item, ItemEvent *event);
unsigned long HuntNearTown(ItemHandle item, ItemEvent *event);
unsigned long HuntNoBullets(ItemHandle item, ItemEvent *event);
void LoadMain3Segment(void);
void DisableMenu(short id);
void EnableMenu(short id);
void ProcessMenu(long choice, short modifiers);
void CheckAppleError(OSErr result);
void InstallAppleEvents(void);
void ProcessAppleEvents(EventRecord event);
OSErr CheckRequiredParameters(AppleEvent event);
pascal OSErr HandleOpenApplication(const AppleEvent *event, AppleEvent *reply, long refCon);
pascal OSErr HandleOpenDocuments(const AppleEvent *event, AppleEvent *reply, long refCon);
pascal OSErr HandlePrintDocuments(const AppleEvent *event, AppleEvent *reply, long refCon);
pascal OSErr HandleQuitApplication(const AppleEvent *event, AppleEvent *reply, long refCon);
void ClearAppleAction(void);
unsigned long TrailScene(ItemHandle item, ItemEvent *event);
unsigned long RationsPanel(ItemHandle item, ItemEvent *event);
unsigned long LandmarkCaption(ItemHandle item, ItemEvent *event);
unsigned long MapPanel(ItemHandle item, ItemEvent *event);
unsigned long UpdateMap(ItemHandle item, ItemEvent *event);
void RefreshLandmark(void);
unsigned long PacePanel(ItemHandle item, ItemEvent *event);
void OpenTrail(void);
short CompletedMapSteps(short leg, long pathIndex);
void CountMapSteps(short path, short *count, short *length);
void DrawMap(void);
void DrawMapPath(short path, Rect *marker);
short MapLegMiles(short leg);
short MapLegSteps(short leg);
void CloseMapPaths(void);
void OpenMapPaths(void);
void MapProgress(short before, short end, short *count, short *length, short path);
unsigned long RaftLanding(ItemHandle item, ItemEvent *event);

/* Buy */
unsigned long BuySupplies(ItemHandle item, ItemEvent *event);
unsigned long NeedFunds(ItemHandle item, ItemEvent *event);
unsigned long NeedOxenOrFood(ItemHandle item, ItemEvent *event);
unsigned long OrderPanel(ItemHandle item, ItemEvent *event);
void DrawOrder(ItemHandle item);
unsigned long StoreHelp(ItemHandle item, ItemEvent *event);
unsigned long StoreField(ItemHandle item, ItemEvent *event);
unsigned long DrawPrices(ItemHandle item, ItemEvent *event);
unsigned long DrawStock(ItemHandle item, ItemEvent *event);
unsigned long TooMuch(ItemHandle item, ItemEvent *event);

/* Config */
void UnlockScores(void);
void LoadScores(short category, ScoreList *list);
void LoadConfiguration(void);
void SetConfigMode(void);
void LockScores(void);
void RefreshScores(short category, ScoreList *list);
void RefreshConfiguration(void);
void CloseConfig(void);
void WriteScores(short category, ScoreList *list);
void WriteConfiguration(void);
void CloseConfigFile(void);
void CreateConfig(void);
void ResetConfig(void);
void LockConfigFile(void);
void OpenConfigFile(void);
void ReadConfigFile(void);
void UnlockConfigFile(void);
Boolean CheckConfigFile(void);
void WriteConfigFile(void);
void ProcessConfigRequest(ATPParamBlock *request);
void CloseMaster(Boolean async);
Boolean FindService(void);
short OpenConfigNetwork(void);
void MasterDelay(void);
void OpenMaster(void);
Boolean SendConfigRequest(short command, Ptr data, short length);
void SendConfigReply(Ptr data, short length);
void ListenForConfig(void);
void ConfigFailure(short message);
void StoreSettings(void);
void ApplySettings(void);
short ConfigFolder(void);
void UpdateNetworkMenu(void);
void ConfigWriteError(short error);
void LoadConfigSegment(void);

/* Display */
void LoadDisplaySegment(void);
void PrepareDisplay(void);
void InitializeDisplay(GrafPtr window, Boolean color, Boolean center);
long EditCommand(short command);
Boolean DisplayEvent(EventRecord *event);
void HideDisplay(WindowPtr window);
void FreeImageBuffers(void);
void SetGamePalette(WindowPtr window, Boolean replace);
void ChooseDisplay(Rect *area, GDHandle *device, short *depth);
void SetItemPort(ItemHandle item, GrafPtr *saved);
short UseItemStyle(ItemHandle item, ItemStyle *style);
ItemHandle FindAction(ItemAction action);
void QueueAction(ItemAction action);
void CloseAction(ItemAction action);
void ProcessActions(void);
void ClearActions(void);
void ResetTimers(void);
void StartTimer(ItemHandle item, unsigned long interval);
void StopTimer(ItemHandle item);
void CheckTimers(void);
void ResetTick(void);
short TextFits(char c, short paste, short width, TEHandle edit);
unsigned long EditField(ItemHandle item, ItemEvent *event);
long FirstField(ItemHandle item);
long LastField(ItemHandle item);
long PreviousField(ItemHandle item);
long NextField(ItemHandle item);
long FieldNumber(ItemHandle item);
void SelectField(ItemHandle item, short start, short end);
Boolean UpdateEditText(ItemHandle item);
ItemHandle NewItem(void);
void DisposeItem(ItemHandle item);
void SuspendItem(ItemHandle item);
void ResumeItem(ItemHandle item);
ItemHandle AddChild(ItemHandle item, short index);
void BroadcastToChildren(ItemHandle item, ItemEvent *event);
unsigned long DispatchToChildren(ItemHandle item, ItemEvent *event);
unsigned long DispatchAtPoint(ItemHandle item, ItemEvent *event);
Rect GetItemBounds(ItemHandle item, unsigned short index);
void SetDialogKeys(ItemHandle item, short button, short accept, short cancel,
                   short restrictEntry, short digits, short fields, short mode);
void ClearDialogKeys(void);
void SaveDialogKeys(void);
void RestoreDialogKeys(void);
void FrameDefault(void);
void PressButton(ItemHandle dialog, unsigned short index);
void SuspendChildren(ItemHandle item);
void ResumeChildren(ItemHandle item);
void UpdateChildren(ItemHandle item, ItemEvent *event, const Rect *area);
void CloseChildren(ItemHandle item);
Boolean RectsOverlap(const Rect *a, const Rect *b);
unsigned long WindowItem(ItemHandle item, ItemEvent *event);
unsigned long PanelItem(ItemHandle item, ItemEvent *event);
unsigned long ControlItem(ItemHandle item, ItemEvent *event);
pascal void ControlAction(ControlHandle control, short part);
unsigned long EditItem(ItemHandle item, ItemEvent *event);
unsigned long PatternItem(ItemHandle item, ItemEvent *event);
unsigned long IconItem(ItemHandle item, ItemEvent *event);
unsigned long DisplayPicture(ItemHandle item, ItemEvent *event);
unsigned long WagonList(ItemHandle item, ItemEvent *event);
unsigned long PictureItem(ItemHandle item, ItemEvent *event);
unsigned long RadioUPanel(ItemHandle item, ItemEvent *event);
unsigned long LabelItem(ItemHandle item, ItemEvent *event);
unsigned long UserItem(ItemHandle item, ItemEvent *event);
long ReadDialog(ItemHandle parent, short id);
void SetItemCharacters(ItemHandle item, short index, Ptr text, long length);
void ReplaceParameters(Handle text);
ItemHandle FindItem(ItemHandle item, short index);
void SetDPItem(ItemHandle item, short index, ItemAction handler, unsigned long message);
void SuspendIndexedItem(ItemHandle item, short index);
void ResumeIndexedItem(ItemHandle item, short index);
Boolean PictureClick(ItemHandle item, short index);
void SetItemAction(ItemHandle item, short index, ItemAction action);
void SetItemPicture(ItemHandle item, short index, short monoID, short colorID,
                    short frame, short depth, Boolean now);
void ItemText(ItemHandle item, short index, Str255 text);
void SetItemText(ItemHandle item, short index, Str255 text);
void SelectItemText(ItemHandle item, short index, short start, short end);
void ApplyItemStyle(ItemHandle item, short index, const ItemStyle *style);
void SetItemFace(ItemHandle item, short index, short value);
void SetItemSize(ItemHandle item, short index, short value);
void SetItemAlignment(ItemHandle item, short index, short value);
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void DrawImage(ImageListHandle list, short index, const Rect *area, short mode);
void DrawImageAt(ImageListHandle list, short index, short left, short top, short mode);
void LoadFrames(ImageListHandle list, SpriteFrame *frames, short start, short count, Boolean high);
void SetImageDepth(ImageListHandle list, short requested);
void DisposeImages(ImageListHandle list);
void PrepareImages(ImageListHandle list);
void ReflectRows(unsigned char *pixels, long stride, long height, long depth, long width);
void ReleaseImageMaps(ImageListHandle list);
void PrepareImage(ImageListHandle list, short index);
void ReleaseImageMap(ImageListHandle list, short index);
void LockImages(ImageListHandle list, short start, short count, Boolean high);
void UnlockImages(ImageListHandle list, short start, short count);
void KeepImages(ImageListHandle list, short start, short count);
void PurgeImages(ImageListHandle list, short start, short count);
void ImagToBitMap(short resource, short index, SpriteFrame *frame, short depth, Boolean useHandle);
ImageRecord *FindImageRecord(Handle resource, short index);
void ReadBitMap(ImageRecord **record, SpriteFrame *frame, short depth, Boolean useHandle);
PixMapHandle ReadPixMap(ImageRecord **record, short depth, Boolean useHandle);
void UnpackColumn(signed char **input, char *dest, short length, short stride);
void PMap256To16(PixMapHandle map, Handle pixels, short palette);
short ReducePixels(unsigned char *source, short height, short stride);

/* Ending */
unsigned long FinalAction(ItemHandle item, ItemEvent *event);
unsigned long EndingAction(ItemHandle item, ItemEvent *event);
long TrainScore(void);
long WagonScore(short slot);
void DrawRightAligned(ConstStr255Param text, short right, short baseline);
unsigned long DrawIndividualScore(ItemHandle item, ItemEvent *event);
unsigned long DrawTrainScore(ItemHandle item, ItemEvent *event);
unsigned long DrawTrainSummary(ItemHandle item, ItemEvent *event);
unsigned long TrainScorePanel(ItemHandle panel, ItemEvent *event);
unsigned long IndividualScorePanel(ItemHandle item, ItemEvent *event);

/* Export */
void CloseFile(short *file);
void InitJournal(void);
short OpenExport(StringPtr name, short *file);
void ExportMessages(TEHandle edit);
void AppendResourceText(short list, short index, TEHandle edit, Boolean newLine);
void AppendJournal(TEHandle edit, Str255 text, Boolean newLine);
short WriteExport(short file, Ptr data, unsigned short length);
void ExportError(short error);

/* Game */
void GameMenu(short choice);
void PageButtons(DialogPtr dialog, short page);
void Introduction(void);
pascal void PictProc(DialogPtr dialog, short item);
void SetDialogControls(DialogPtr dialog, short third, short first);
void ToggleSound(void);

/* Hunt */
void BeginHunt(void);
unsigned long HuntIntro(ItemHandle item, ItemEvent *event);
void RecordHunt(unsigned char pounds, short used);
void PrepareHuntEffects(void);
void CloseHunt(void);
unsigned long HuntDialog(ItemHandle item, ItemEvent *event);
unsigned long HuntPanel(ItemHandle item, ItemEvent *event);
void DrawHuntScene(Rect *area);
void AddAnimal(void);
void MoveAnimal(SpriteState *sprite);
void StartHuntMarker(Point where);
void MoveHuntMarker(SpriteState *marker);
void ResetHunt(void);
void AddHuntScenery(short first, short choices, short kind, short mode);
void UpdateHuntScenery(SpriteState *sprite);
void OrderHuntSprite(Animator *animator, SpriteState *sprite);

/* Message */
void LoadMessageSegment(void);
unsigned long MessageAction(ItemHandle item, ItemEvent *event);
unsigned long JournalPanel(ItemHandle item, ItemEvent *event);
unsigned long ScrollAction(ItemHandle item, ItemEvent *event);
void ReceiveJournal(Ptr bytes);
void ClearJournal(void);
void ProcessJournal(JournalQueue *queue);
void TrimJournal(void);
void Lowercase(Str255 text);
void UpdateJournal(ItemHandle item);
unsigned char *SaveEntry(unsigned char *packet);
void AddHeading(long date);
void RebuildJournal(void);
void InitJournalPanel(ItemHandle item);
void DrawJournal(ItemHandle item, short start, short stop);
Boolean ReadEntry(ItemHandle item, Boolean indexed, unsigned char **entry,
                  short *index, short *line, Message *message);
void ReadRange(ItemHandle item, short first, short stop, Message *destination, short *count);
void ReadFollowing(ItemHandle item, short stop, Message *last, Message *destination, short *count);
void AppendEntries(ItemHandle item, short added, unsigned char *entry);
void ScrollJournal(ItemHandle item, short old, short next);
void FollowJournal(ItemHandle item);
void FormatMessage(ItemHandle item, unsigned char *entry, short index,
                   short *line, Message *message);
Boolean SkipMessage(unsigned char *entry);
unsigned char *NextMsg(unsigned char *message);
void AppendChar(Str255 text, unsigned char c);
void AppendSupply(Str255 text, short item, long amount);
short LastComma(ConstStr255Param text);
void JournalEvent(Str255 text, unsigned char *entry);
void JournalDate(Str255 text, unsigned char *entry);
void JournalProposal(Str255 text, unsigned char *entry);
void JournalSupplies(Str255 text, unsigned char *entry);
void JournalNote(Str255 text, WagonNote *note);
void JournalTrade(Str255 text, unsigned char *entry);
void JournalDecision(Str255 text, unsigned char *entry);
void ResetMessage(Message *message);
void InsertMember(Str255 text, unsigned char detail);
void InsertLeader(Str255 text, unsigned char detail, Boolean initial);
void WrapMessage(ItemHandle item, Message *message);

/* Management */
void IncorrectPassword(void);
void ChangePassword(void);
pascal Boolean FilterChangePassword(DialogPtr dialog, EventRecord *event, short *item);
void MissingPassword(void);
void DisableManagement(void);
void EnableManagement(void);
void ManageLegends(void);
void FillLegendsList(ListHandle list);
pascal void LegendCell(short message, Boolean selected, Rect *rect, Cell cell,
                       short offset, short length, ListHandle list);
pascal void DrawList(DialogPtr dialog, short item);
pascal Boolean FilterLegendList(DialogPtr dialog, EventRecord *event, short *item);
ListHandle InstallLegendList(DialogPtr dialog, short item, Boolean scroll,
                             char flags, long draw);
void RemoveLegendList(DialogPtr dialog);
void ManagementMenu(short item);
void NetworkOptions(void);
void RemovePasswordField(void);
pascal Boolean FilterPassword(DialogPtr dialog, EventRecord *event, short *item);
void InstallPasswordField(DialogPtr dialog, short field);
void ReadPasswordField(Str255 text);
short ConfirmNetworkUser(Str255 text);
void WarnNetworkUser(void);
pascal Boolean FilterTimeOptions(DialogPtr dialog, EventRecord *event, short *item);
void DrawTimeOptions(DialogPtr dialog);
void TimeOptions(void);

/* Model */
Boolean HasOccupation(const Model *model, short occupation);
void CopyModel(Model *model, Model *copy);
void ModelIdle(void);
void LoadModelSegment(void);
void InitTravel(void);
void CloseModel(void);
Boolean CheckPartySupplies(void);
void ReceiveEvent(Ptr bytes);
void SendPartyEvent(unsigned char recipient, short route, unsigned char kind,
                    unsigned char detail, short first, short second);
void ReceiveModel(Ptr bytes);
void SendModelCommand(unsigned char command, unsigned char detail, long value, short extra);
void ReceiveCommand(Ptr bytes);
Boolean CheckWagonRepairs(void);
Boolean AcceptSender(unsigned char source, short route);
short MinimumOxen(void);
void CheckEmptyWagons(void);
void UpdateWagonWeights(void);
void AdvanceGame(void);
void MemberDeath(Record *party, short slot, short member, short event);
void RemoveParty(Record *party, short slot);
void RollSupplyLoss(short chance, Record *party, short *lost);
void AdvanceClock(VBLTask *task);
void NextDay(void);
void TravelDay(void);
void BroadcastEventDetail(unsigned char event, unsigned char detail);
Boolean RollPrecipitation(void);
void SetRiverDimensions(void);
void SendModel(void);
void BroadcastSupplies(unsigned char event, unsigned char slot, short *items, long cents);
short RollTemperature(void);
void BroadcastTrailEvent(unsigned char event);
void BroadcastPartyEvent(unsigned char event, unsigned char slot,
                         unsigned char member, Boolean flag);
void AbandonedWagon(void);
void BrokenLimb(void);
void CheckWagonLoad(void);
void CheckOxenLoad(void);
void BreakPart(void);
short ChoosePartyMember(const Record *party);
void ChooseParty(Record **party, short *slot);
void Illness(Record *party, short slot);
void FogOrHail(void);
void FindFood(Record *party, short slot);
void DelayTravel(short days);
void OxWanders(void);
void LoseMember(void);
void LoseTrail(void);
void RandomEvents(void);
void RoughTrail(void);
void SickOx(void);
void SnakeBite(void);
void Spoilage(void);
void SnowboundWagon(void);
void SevereWeather(void);
void Theft(void);
void WagonFire(void);
void CheckWaterAndGrass(void);
void GatherFruit(Record *party, short slot);

/* Raft */
void BeginRafting(void);
unsigned long RaftIntro(ItemHandle item, ItemEvent *event);
unsigned long RaftDialog(ItemHandle item, ItemEvent *event);
unsigned long RaftAction(ItemHandle item, ItemEvent *event);
void CreateRaftMarker(void);
void UpdateRaftMarker(SpriteState *sprite);
void CreateRaft(void);
void SteerRaft(SpriteState *sprite);
void CreateBanks(Animator *animator);
void SetRaftFrameDelay(SpriteState *sprite);
void CreateRock(void);
Boolean RockHitsRaft(SpriteState *sprite);
void MoveRock(SpriteState *sprite);
void PlaceBeforeKind(Animator *animator, SpriteState *sprite, short kind);
void DrawRaftBackground(Rect *clip);
void LoseRaftOxen(short chance);
void LoseRaftMembers(short chance);
void LoseRaftSupplies(short chance);
void ReportRaftDamage(void);

/* River */
unsigned long RiverDialog(ItemHandle item, ItemEvent *event);
void RiverLosses(void);
void CrossRiver(void);
unsigned long NoCaulking(ItemHandle item, ItemEvent *event);
unsigned long ShowRiver(ItemHandle item, ItemEvent *event);
unsigned long AnimateRiver(ItemHandle item, ItemEvent *event);
unsigned long WaitForCrossing(ItemHandle item, ItemEvent *event);
void DrawWagonCounts(short ready, short waiting, Rect readyArea, Rect waitingArea);
void StartCrossing(short choice);
unsigned long CrossingNotice(ItemHandle item, ItemEvent *event);
unsigned long DrawCrossingLosses(ItemHandle item, ItemEvent *event);
short RiverDifficulty(void);
void SendCrossingLosses(void);
unsigned long FerryCost(ItemHandle item, ItemEvent *event);
unsigned long NoFerry(ItemHandle item, ItemEvent *event);
void RiverNotice(ItemHandle item, ItemEvent *event);
unsigned long RiverHelp(ItemHandle item, ItemEvent *event);
unsigned long GuideCost(ItemHandle item, ItemEvent *event);
void LoseOxen(short chance);
void LosePeople(short chance);
void LoseSupplies(short chance);

/* Startup */
void EnterLobby(void);
void LeaveLobby(void);
void UpdateLobby(void);
void ReceiveLobby(Ptr bytes);
unsigned long Welcome(ItemHandle item, ItemEvent *event);
unsigned long SignUp(ItemHandle ph, ItemEvent *event);
unsigned long NameRequired(ItemHandle item, ItemEvent *event);
unsigned long OccupationHelp(ItemHandle item, ItemEvent *event);
void StartLocalJourney(void);
unsigned long ChooseDeparture(ItemHandle item, ItemEvent *event);

/* UnPack */
void LoadUnPackSegment(void);
Ptr UnpackImage(Ptr source, Ptr pixels);
void ExpandSigned(const unsigned char *input, unsigned char *output,
                  unsigned short limit, unsigned short bits);
unsigned short ApplyDeltas(const unsigned char *input, unsigned char *output,
                           unsigned short width, unsigned short bits);
unsigned short UnpackBlocks(const unsigned char *input, unsigned char *output,
                            unsigned short length);

#endif
