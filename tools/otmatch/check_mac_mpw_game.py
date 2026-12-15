"""Recompile the Mac helpers with MPW C, or compare an existing MPW object."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

from check_mac_mpw import read_object, unpack_globals
from check_mac_scopes import (CD_SHA256, ROOT, check_evidence, inventory, jump_table,
                              mac_resources, require, word)
from mac_mpw_guest import GAME_KIT, verify
from check_mac_sane import check_decimals


OBJECT = 'd1347b6e66b40db253962e54e6039450b6e7108383076abbf7819c1715020c17'
SCOPES = (
    ('DecodeAboutString', 2, 0x0acc),
    ('EncodeAboutString', 2, 0x0afc),
    ('ParseHex', 3, 0x0600),
    ('FormatHex', 3, 0x0672),
    ('FILTERUNLOCKDIALOG', 3, 0x0960),
    ('OptionKeyDown', 3, 0x0ffc),
    ('CheckResourceCount', 3, 0x1776),
    ('CountFileResources', 3, 0x17e0),
    ('GetCornerRect', 4, 0x0f2e),
    ('CompareNames', 4, 0x1ec0),
    ('DrawAmount', 4, 0x264e),
    ('CloseSurface', 6, 0x0422),
    ('UnlockSurface', 6, 0x04a6),
    ('NewSprite', 6, 0x04d0),
    ('AppendSprite', 6, 0x04f4),
    ('InsertSprite', 6, 0x053c),
    ('UnlinkSprite', 6, 0x05b8),
    ('DisposeSprite', 6, 0x0618),
    ('CloseAnimator', 6, 0x022e),
    ('SetSpriteBounds', 6, 0x0750),
    ('CreateSprite', 6, 0x064a),
    ('ReleaseFrames', 6, 0x07bc),
    ('MONOCHROMEINDEX', 6, 0x080e),
    ('MoveSprite', 6, 0x0a10),
    ('SetSpriteFrame', 6, 0x0a90),
    ('SetFrameRange', 6, 0x071e),
    ('ShowSprite', 6, 0x0b9e),
    ('HideSprite', 6, 0x0bbc),
    ('EncloseRects', 6, 0x1558),
    ('RectsTouch', 6, 0x15b4),
    ('CheckRequiredParameters', 7, 0x1088),
    ('EXCLUDEFILE', 7, 0x0356),
    ('DisableMenu', 7, 0x0dbc),
    ('EnableMenu', 7, 0x0dd2),
    ('TextFits', 10, 0x0b8e),
    ('RectsOverlap', 10, 0x1c48),
    ('UnlockImages', 10, 0x4078),
    ('PurgeImages', 10, 0x4126),
    ('NewItem', 10, 0x146a),
    ('SuspendItem', 10, 0x150a),
    ('ResumeItem', 10, 0x1558),
    ('BroadcastToChildren', 10, 0x167a),
    ('DispatchToChildren', 10, 0x16b8),
    ('DispatchAtPoint', 10, 0x1722),
    ('GetItemBounds', 10, 0x17a4),
    ('FindItem', 10, 0x332e),
    ('SuspendIndexedItem', 10, 0x33fc),
    ('ResumeIndexedItem', 10, 0x341c),
    ('SetItemAction', 10, 0x3490),
    ('SuspendChildren', 10, 0x1b0a),
    ('ResumeChildren', 10, 0x1b3e),
    ('UpdateChildren', 10, 0x1b82),
    ('UnpackColumn', 10, 0x44e2),
    ('DrawRightAligned', 11, 0x0342),
    ('SetDialogControls', 13, 0x0202),
    ('UnpackBlocks', 21, 0x0a7c),
    ('ResetMessage', 15, 0x2cec),
    ('Lowercase', 15, 0x07b0),
    ('AppendChar', 15, 0x1a34),
    ('LastComma', 15, 0x1b74),
    ('DRAWLIST', 16, 0x0b9e),
    ('HasRecordKind', 17, 0x0020),
    ('CopyModel', 17, 0x0086),
    ('SetRaftFrameDelay', 18, 0x0ef6),
    ('FrameButton', 1, 0x00b0),
    ('FRAMEDIALOGITEM', 1, 0x00f0),
    ('ControlSelected', 1, 0x0436),
    ('DialogItem', 1, 0x04b2),
    ('DialogBounds', 1, 0x04d4),
    ('SetItemValue', 1, 0x050e),
    ('SelectRadioButton', 1, 0x0536),
    ('RectSize', 1, 0x05a2),
    ('GameRandom', 1, 0x0696),
    ('CountFlags', 1, 0x0aea),
    ('SAMESTRING', 1, 0x0bda),
    ('FINDSTRING', 1, 0x0c28),
    ('ClearHandle', 1, 0x1164),
    ('ClearPointer', 1, 0x1248),
    ('CloseOffscreenPort', 1, 0x0f82),
    ('FillBytes', 1, 0x13a2),
    ('RetainErrorResources', 1, 0x1c2a),
    ('AppendNumber', 1, 0x1d38),
    ('LookupError', 1, 0x1db0),
    ('PreviousLine', 1, 0x26e0),
    ('CountLines', 1, 0x26a8),
    ('ReleaseIcons', 1, 0x2786),
    ('SetIconText', 1, 0x27ca),
    ('FINISHCOMMAND', 1, 0x2cc0),
    ('SoundHeaderOffset', 1, 0x2cec),
    ('OrderHuntSprite', 14, 0x2ac0),
    ('PlaceBeforeKind', 18, 0x1744),
    ('RollSupplyLoss', 17, 0x2382),
    ('ChoosePartyMember', 17, 0x3672),
    ('HANDLEOPENAPPLICATION', 7, 0x10d4),
    ('FillHandle', 1, 0x117e),
    ('CodeChecksum', 3, 0x17a2),
    ('CheckCodeResources', 3, 0x16b6),
    ('ReleaseImageMap', 10, 0x3f3c),
    ('ReleaseImageMaps', 10, 0x3d5e),
    ('DisposeImages', 10, 0x3ad6),
    ('ItemText', 10, 0x3588),
    ('AddChild', 10, 0x15aa),
    ('DialogKey', 1, 0x032a),
    ('FILTERDIALOGKEYS', 1, 0x11b6),
    ('SetDefaultButton', 1, 0x08d4),
    ('FILTERNAMEFIELD', 3, 0x027e),
    ('LockSurface', 6, 0x0454),
    ('GetWordString', 4, 0x0b3a),
    ('NextDay', 17, 0x24ae),
    ('RollPrecipitation', 17, 0x2d5c),
    ('RollTemperature', 17, 0x2f20),
    ('ChooseParty', 17, 0x36ce),
    ('DelayTravel', 17, 0x39f0),
    ('CheckPartySupplies', 17, 0x0df2),
    ('SetRiverDimensions', 17, 0x2dbc),
    ('UpdateWagonWeights', 17, 0x205a),
    ('RectArea', 1, 0x151c),
    ('IconBounds', 1, 0x2646),
    ('CountAvailablePackets', 1, 0x209e),
    ('ReservePacket', 1, 0x21e0),
    ('QueueMessage', 1, 0x22b8),
    ('SendMessage', 1, 0x2130),
    ('BroadcastTrailEvent', 17, 0x2f8a),
    ('BroadcastEventDetail', 17, 0x2d12),
    ('BroadcastPartyEvent', 17, 0x2fce),
    ('SendPartyEvent', 17, 0x0f4e),
    ('SnowboundWagon', 17, 0x418e),
    ('LoseTrail', 17, 0x3b12),
    ('FindFood', 17, 0x399e),
    ('OxWanders', 17, 0x3a1e),
    ('LoseMember', 17, 0x3a8e),
    ('SnakeBite', 17, 0x403a),
    ('BrokenLimb', 17, 0x314a),
    ('RoughTrail', 17, 0x3e40),
    ('CheckWaterAndGrass', 17, 0x4576),
    ('SickOx', 17, 0x3f0a),
    ('FogOrHail', 17, 0x3900),
    ('SevereWeather', 17, 0x41cc),
    ('MinimumOxen', 17, 0x1ef4),
    ('RiverDifficulty', 19, 0x1168),
    ('LoseOxen', 19, 0x1456),
    ('LosePeople', 19, 0x14de),
    ('LoseSupplies', 19, 0x1584),
    ('RiverLosses', 19, 0x0246),
    ('CrossRiver', 19, 0x0330),
    ('SendCrossingLosses', 19, 0x11ba),
    ('SendModelCommand', 17, 0x10e4),
    ('SendModel', 17, 0x2e64),
    ('BroadcastSupplies', 17, 0x2e96),
    ('WagonFire', 17, 0x44da),
    ('Spoilage', 17, 0x40de),
    ('GatherFruit', 17, 0x4672),
    ('AbandonedWagon', 17, 0x302a),
    ('BreakPart', 17, 0x3530),
    ('CheckWagonLoad', 17, 0x3202),
    ('CheckOxenLoad', 17, 0x339e),
    ('Theft', 17, 0x42cc),
    ('RemoveParty', 17, 0x2212),
    ('MemberDeath', 17, 0x21a2),
    ('Illness', 17, 0x3786),
    ('RandomEvents', 17, 0x3b86),
    ('CheckEmptyWagons', 17, 0x1f94),
    ('TravelDay', 17, 0x2534),
    ('AdvanceGame', 17, 0x214c),
    ('InitTravel', 17, 0x0bee),
    ('CheckWagonRepairs', 17, 0x1d9a),
    ('AcceptSender', 17, 0x1eea),
    ('ReceiveEvent', 17, 0x0ec6),
    ('ReceiveModel', 17, 0x0f92),
    ('MapLegMiles', 7, 0x1ff2),
    ('MapLegSteps', 7, 0x20c4),
    ('ReceiveCommand', 17, 0x1132),
    ('ResetHandlers', 1, 0x2084),
    ('RemoveHandler', 1, 0x20cc),
    ('DrainMessages', 1, 0x23ea),
    ('DispatchMessages', 1, 0x2224),
    ('LeaveLobby', 20, 0x012e),
    ('UpdateLobby', 20, 0x0188),
    ('CloseModel', 17, 0x0d8e),
    ('AdvanceClock', 17, 0x23fa),
    ('FindAction', 10, 0x08fe),
    ('QueueAction', 10, 0x0932),
    ('DisposeItem', 10, 0x1480),
    ('CloseAction', 10, 0x095c),
    ('ProcessActions', 10, 0x09b6),
    ('ClearActions', 10, 0x09fe),
    ('ResetTimers', 10, 0x0a0a),
    ('StartTimer', 10, 0x0a42),
    ('StopTimer', 10, 0x0a98),
    ('CheckTimers', 10, 0x0ae2),
    ('ResetTick', 10, 0x0b7e),
    ('LoadDisplaySegment', 10, 0x0004),
    ('LoadUnPackSegment', 21, 0x0004),
    ('LoadModelSegment', 17, 0x0be6),
    ('LoadMain2Segment', 4, 0x1f06),
    ('LoadMain3Segment', 7, 0x0db4),
    ('LoadMessageSegment', 15, 0x0004),
    ('LoadConfigSegment', 9, 0x120c),
    ('LoadAnimatorSegment', 6, 0x3a38),
    ('SetSessionValue', 1, 0x2090),
    ('ShowEventPicture', 4, 0x0d8a),
    ('ModelIdle', 17, 0x0106),
    ('CheckConfigTimeout', 1, 0x1562),
    ('ServiceIdle', 1, 0x1904),
    ('SetItemPort', 10, 0x083a),
    ('UseItemStyle', 10, 0x0884),
    ('SetItemHandler', 10, 0x3378),
    ('UpdateEditText', 10, 0x13b6),
    ('ApplyItemStyle', 10, 0x3690),
    ('SetItemFace', 10, 0x36f8),
    ('SetItemSize', 10, 0x3748),
    ('SetItemAlignment', 10, 0x3798),
    ('RiverNotice', 19, 0x1308),
    ('NoCaulking', 19, 0x04ee),
    ('NoFerry', 19, 0x12c6),
    ('FerryCost', 19, 0x1284),
    ('GuideCost', 19, 0x1414),
    ('RiverHelp', 19, 0x137c),
    ('RiverDialog', 19, 0x0004),
    ('ShowRiver', 19, 0x0530),
    ('CrossingNotice', 19, 0x0f10),
    ('StartCrossing', 19, 0x0d6c),
    ('DrawWagonCounts', 19, 0x0cd0),
    ('WaitForCrossing', 19, 0x0a2c),
    ('DrawCrossingLosses', 19, 0x0f72),
    ('AnimateRiver', 19, 0x0584),
    ('RefreshLandmark', 7, 0x19bc),
    ('EndCrossing', 4, 0x2418),
    ('FormatAmount', 1, 0x097c),
    ('DrawStatusHeading', 4, 0x25da),
    ('DrawStatusLabel', 4, 0x26a0),
    ('DrawThermometer', 4, 0x2f5a),
    ('DrawStatus', 4, 0x27a8),
    ('MonitorStatus', 4, 0x2dc4),
    ('ShowStatus', 4, 0x26ce),
    ('DeathAction', 4, 0x0c60),
    ('PrepareImage', 10, 0x3d90),
    ('PrepareImages', 10, 0x3b1c),
    ('OpenImages', 10, 0x37e8),
    ('SetImageDepth', 10, 0x3a94),
    ('KeepImages', 10, 0x40c8),
    ('LockImages', 10, 0x3fd2),
    ('LoadFrames', 10, 0x3a0e),
    ('DrawImage', 10, 0x385a),
    ('DrawImageAt', 10, 0x39da),
    ('SetItemPicture', 10, 0x34be),
    ('DisplayPicture', 10, 0x2932),
    ('FindImageRecord', 10, 0x41fc),
    ('CompletedMapSteps', 7, 0x1c82),
    ('MapProgress', 7, 0x2278),
    ('CountMapSteps', 7, 0x1d34),
    ('DrawMapPath', 7, 0x1f68),
    ('DrawMap', 7, 0x1e6a),
    ('OpenMapPaths', 7, 0x223e),
    ('CloseMapPaths', 7, 0x2214),
    ('UpdateMap', 7, 0x193a),
    ('MapPanel', 7, 0x1860),
    ('BroadcastTrailAction', 1, 0x05ea),
    ('NoTollMoney', 1, 0x32be),
    ('ContinueAction', 1, 0x3316),
    ('SendRoute', 1, 0x33aa),
    ('ResumeTravel', 1, 0x33c8),
    ('ChooseRoute', 1, 0x3478),
    ('TravelBlocked', 1, 0x35e6),
    ('TimeOutAction', 1, 0x377c),
    ('PauseTravel', 1, 0x37f8),
    ('ShowTrail', 1, 0x383c),
    ('OpenTrail', 7, 0x1b88),
    ('ChoosePace', 4, 0x1f0e),
    ('SamePace', 4, 0x1f7c),
    ('PaceHelp', 4, 0x200a),
    ('ChangePace', 4, 0x207c),
    ('ChooseRations', 4, 0x21c6),
    ('SameRations', 4, 0x2260),
    ('RationsHelp', 4, 0x2338),
    ('ChangeRations', 4, 0x23aa),
    ('VisitStore', 7, 0x0004),
    ('StoreUnavailable', 7, 0x0074),
    ('RationsPanel', 7, 0x15ea),
    ('TalkToTraveler', 4, 0x398e),
    ('BeginTalk', 4, 0x3ae6),
    ('TalkOptions', 4, 0x3b34),
    ('FormatMoney', 1, 0x09f0),
    ('DrawOccupation', 4, 0x305a),
    ('ShowOccupation', 4, 0x314a),
    ('DrawPartyHealth', 4, 0x31c6),
    ('ShowPartyHealth', 4, 0x33b0),
    ('DrawSupplies', 4, 0x3632),
    ('ShowSupplies', 4, 0x3820),
    ('WagonStatus', 4, 0x3562),
    ('TalkToWagon', 4, 0x3bec),
    ('WriteToWagons', 4, 0x3e26),
    ('Welcome', 20, 0x071c),
    ('NameRequired', 20, 0x0b02),
    ('OccupationHelp', 20, 0x0b72),
    ('StartLocalJourney', 20, 0x0be4),
    ('ChooseDeparture', 20, 0x0d10),
    ('SignUp', 20, 0x07ae),
    ('PktAddFilter', 1, 0x1ff4),
    ('InitJournal', 12, 0x0046),
    ('EnterLobby', 20, 0x0004),
    ('ReceiveLobby', 20, 0x036c),
    ('NextMsg', 15, 0x191a),
    ('AppendJournal', 12, 0x01f0),
    ('AppendResourceText', 12, 0x01be),
    ('ExportMessages', 12, 0x0156),
    ('CloseFile', 12, 0x0004),
    ('OpenExport', 12, 0x009a),
    ('ExportError', 12, 0x02d2),
    ('WriteExport', 12, 0x0268),
    ('SkipMessage', 15, 0x175a),
    ('APPENDSTRING', 1, 0x0bb4),
    ('REPLACESTRING', 1, 0x0cac),
    ('INSERTSTRING', 1, 0x0cf4),
    ('LeaderName', 1, 0x0a58),
    ('AppendSupply', 15, 0x1a64),
    ('JournalDate', 15, 0x216a),
    ('InsertMember', 15, 0x2d2c),
    ('InsertLeader', 15, 0x2e18),
    ('WrapMessage', 15, 0x2ec6),
    ('JournalNote', 15, 0x25d8),
    ('JournalSupplies', 15, 0x23e6),
    ('JournalTrade', 15, 0x26f0),
    ('JournalProposal', 15, 0x2208),
    ('FormatMessage', 15, 0x14ac),
    ('JournalDecision', 15, 0x28b8),
    ('JournalEvent', 15, 0x1bc2),
    ('ReadEntry', 15, 0x0c4c),
    ('ReadRange', 15, 0x0d22),
    ('ReadFollowing', 15, 0x0dda),
    ('InitJournalPanel', 15, 0x0a8a),
    ('DrawJournal', 15, 0x0b0a),
    ('FollowJournal', 15, 0x13be),
    ('ClearJournal', 15, 0x0526),
    ('SaveEntry', 15, 0x0890),
    ('AddHeading', 15, 0x092e),
    ('ProcessJournal', 15, 0x0556),
    ('UpdateJournal', 15, 0x080a),
    ('ReceiveJournal', 15, 0x045e),
    ('TrimJournal', 15, 0x05a0),
    ('RebuildJournal', 15, 0x0964),
    ('ScrollAction', 15, 0x03be),
    ('MessageAction', 15, 0x000c),
    ('ScrollJournal', 15, 0x109c),
    ('AppendEntries', 15, 0x0e60),
    ('JournalPanel', 15, 0x00e8),
    ('InitMessagePanel', 3, 0x139c),
    ('PageButtons', 13, 0x0024),
    ('PICTPROC', 13, 0x0176),
    ('Introduction', 13, 0x00ac),
    ('ToggleSound', 13, 0x0250),
    ('GameMenu', 13, 0x0004),
    ('ClearDialogKeys', 10, 0x1900),
    ('SaveDialogKeys', 10, 0x1942),
    ('RestoreDialogKeys', 10, 0x1992),
    ('SetDialogKeys', 10, 0x181e),
    ('FrameDefault', 10, 0x19c4),
    ('NeedFunds', 8, 0x063c),
    ('NeedOxenOrFood', 8, 0x069c),
    ('StoreHelp', 8, 0x0986),
    ('TooMuch', 8, 0x0c4c),
    ('StoreField', 8, 0x09f2),
    ('PressButton', 10, 0x1a82),
    ('CloseChildren', 10, 0x1bfe),
    ('SelectField', 10, 0x1380),
    ('FirstField', 10, 0x1188),
    ('LastField', 10, 0x11ea),
    ('PreviousField', 10, 0x123c),
    ('NextField', 10, 0x12ac),
    ('EditCommand', 10, 0x0224),
    ('DrawPrices', 8, 0x0a34),
    ('DrawStock', 8, 0x0b46),
    ('DrawOrder', 8, 0x07ee),
    ('OrderPanel', 8, 0x06fc),
    ('BuySupplies', 8, 0x0004),
    ('PictureClick', 10, 0x343c),
    ('PatternItem', 10, 0x2794),
    ('IconItem', 10, 0x2828),
    ('PictureItem', 10, 0x2cc6),
    ('ReplaceParameters', 10, 0x32c0),
    ('SetItemCharacters', 10, 0x3224),
    ('SetItemText', 10, 0x35f8),
    ('SelectItemText', 10, 0x3626),
    ('LabelItem', 10, 0x2eb6),
    ('EditItem', 10, 0x25ee),
    ('CONTROLACTION', 10, 0x25ac),
    ('ControlItem', 10, 0x2374),
    ('ReadDialog', 10, 0x3022),
    ('ChoiceList', 10, 0x2d6e),
    ('WagonList', 10, 0x2a8a),
    ('ChooseDisplay', 10, 0x0766),
    ('FreeImageBuffers', 10, 0x06a8),
    ('PMap256To16', 10, 0x4572),
    ('ReadPixMap', 10, 0x4394),
    ('ReadBitMap', 10, 0x4260),
    ('ImagToBitMap', 10, 0x4176),
    ('InitAnimator', 6, 0x0004),
    ('ResetSurface', 6, 0x004c),
    ('MakeMask', 6, 0x0864),
    ('ShiftSprite', 6, 0x0972),
    ('SurfaceMap', 6, 0x0ef0),
    ('OpenSurface', 6, 0x0260),
    ('StepAnimator', 6, 0x0076),
    ('Scriptor', 6, 0x0bd8),
    ('DrawSprites', 6, 0x0f1e),
    ('MaskPixels', 6, 0x15f8),
    ('CopyPixels', 6, 0x1706),
    ('ExpandSigned', 21, 0x088e),
    ('ApplyDeltas', 21, 0x09c4),
    ('UnpackImage', 21, 0x000c),
    ('BeginRafting', 18, 0x0004),
    ('LoseRaftOxen', 18, 0x1890),
    ('LoseRaftMembers', 18, 0x18ea),
    ('LoseRaftSupplies', 18, 0x198a),
    ('CreateRaftMarker', 18, 0x06f0),
    ('SteerRaft', 18, 0x0d58),
    ('CreateRaft', 18, 0x0cae),
    ('DrawRaftBackground', 18, 0x17a0),
    ('CreateBanks', 18, 0x0dec),
    ('RaftIntro', 18, 0x00d0),
    ('RockHitsRaft', 18, 0x10aa),
    ('MoveRock', 18, 0x13c0),
    ('ReportRaftDamage', 18, 0x19f0),
    ('FinishRafting', 4, 0x20b8),
    ('RaftAction', 18, 0x01be),
    ('RaftLanding', 7, 0x2316),
    ('FinalAction', 11, 0x0004),
    ('EndingAction', 11, 0x00ee),
    ('TrainScore', 11, 0x01ee),
    ('WagonScore', 11, 0x0224),
    ('DrawIndividualScore', 11, 0x0370),
    ('DrawTrainScore', 11, 0x0cf2),
    ('DrawTrainSummary', 11, 0x1004),
    ('TrainScorePanel', 11, 0x1214),
    ('IndividualScorePanel', 11, 0x147e),
    ('InsertScore', 4, 0x1c34),
    ('SaveScores', 4, 0x1cca),
    ('ReadScores', 4, 0x1ce6),
    ('FindScore', 4, 0x1d08),
    ('GetScore', 4, 0x1d60),
    ('ScoreCount', 4, 0x1dae),
    ('OpenScoreFile', 4, 0x1dba),
    ('DeleteScore', 4, 0x1dd6),
    ('RemoveScore', 4, 0x1e42),
    ('QualifyingRank', 4, 0x1e70),
    ('LegendsDialog', 5, 0x0004),
    ('DrawLegends', 5, 0x00e2),
    ('InitLegends', 5, 0x02b6),
    ('TitleDialog', 5, 0x0376),
    ('TitlePicture', 5, 0x052e),
    ('RaftDialog', 18, 0x015c),
    ('CreateRock', 18, 0x0f08),
    ('UpdateRaftMarker', 18, 0x0780),
    ('AboutDialog', 2, 0x0004),
    ('FILTERABOUTDIALOG', 2, 0x01f8),
    ('PrepareCredits', 2, 0x032e),
    ('DrawAboutDialog', 2, 0x04ac),
    ('DrawCreditPanel', 2, 0x04e4),
    ('DrawKilobytes', 2, 0x061c),
    ('DrawSystemLabel', 2, 0x0658),
    ('DrawSystemInfo', 2, 0x06a8),
    ('SaveRegistration', 2, 0x09b2),
    ('ABOUTCAPTION', 2, 0x0b0c),
    ('SetAboutRegistration', 2, 0x0b98),
    ('SetupDialog', 2, 0x0ba0),
)


def build(kit, source, output):
    output.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='mpw-', dir=output.resolve()))
    print(work, flush=True)
    for name in GAME_KIT:
        filename = 'mps-nearest' if name == 'mps-runner' else name
        (work/name).write_bytes(verify((kit/filename).read_bytes(), name, GAME_KIT))
    (work/'helpers.c').write_bytes(source)
    shutil.copyfile(Path(__file__).with_name('mac_mpw_guest.py'), work/'guest.py')
    command = ['/usr/bin/env', '-i', 'PATH=/usr/bin:/bin:/usr/sbin:/sbin', 'LANG=C',
               '/usr/bin/unshare', '--mount', '--propagation', 'private', '--net',
               '--pid', '--fork', '/usr/bin/python3', '-I', '-B', 'guest.py']
    if os.name == 'nt':
        command = ['wsl.exe', '--exec', *command]
    subprocess.run(command, cwd=work, check=True, timeout=120)
    return (work/'helpers.o').read_bytes()


# These fourteen unrelocated library functions are unique in Main. Pin each
# body from Interface323.o separately, without adding it to game coverage.
INTERFACE = {
    'GETHANDLESIZE': (0x484c, 14,
        'c4d1856bc26d2e83dfe7185470f5fb56c04e205ad053bfafa46c0dce6d092f40'),
    'PBOPEN': (0x48ae, 18,
        'cf94a492009b57742535da212488a6b38a0999432b573eef1e7dc4268dbad793'),
    'PBWRITE': (0x48d2, 18,
        '37bf3f85e016d5a9170e0cf022945ab4d64ef9aadcbafaa959f2c1bde68296cd'),
    'FSCLOSE': (0x491a, 26,
        'ac6a7e8e32243c32485d067a7caa3acaf3cbbd6e2c95c1d4fbdadbf46d07cbd7'),
    'FLUSHVOL': (0x49ac, 32,
        'fa84f583c3c62aace680b92d7ad8e829ff33b7b895415b01585cac5022df9645'),
    'RSTFLOCK': (0x4a68, 36,
        '85d0ba4ac73570994961458a61a0e77d0741f7f47bc41338b2a56f03177e01ec'),
    'GETFINFO': (0x4934, 54,
        '73440decb8f9526ac548a5e74fc147b7bdd9903183eb61940ed2477e4441d459'),
    'SETFINFO': (0x4a2e, 58,
        '6bdf973b9ff3826cd8df19c0ee80f21708eda14aafd40bfe372b3124b711d1a6'),
    'PURGESPACE': (0x4c50, 20,
        'b195ebbaf1cfca1957ac6038fc66407af80fecdd74906bd0116aebc1a3e15b3a'),
    'HANDTOHAND': (0x5200, 22,
        '5bceb01d715e32d66c1d78223668961528a1c28e0796d51d8edfc25f93609075'),
    'PTRTOHAND': (0x5216, 28,
        'e29f4cc563a2e6d9d76d48cd52f940f7cb62f1b45d61250aec33830147b7f89d'),
    'GETINDSTRING': (0x5232, 70,
        '36603e3ac92ab8c052640ab74e20a3985f1cb9e161d0bf9b449ae7b5d1fb5a34'),
    'NUMTOSTRING': (0x5614, 18,
        '7f934ffaf96f2fc07d92d3cb998263b89d286b9317c51c69bb91c644d9ffbc35'),
    'STRIPADDRESS': (0x5626, 26,
        '012a10fdedf46e3c71593bc0eb475a1552ba437ce7b7b03bab322c11877855e5'),
}


# Runtime323.o exports these labels eight bytes into ULMULTS, LDIVTS
# and LMODTS. The hashes cover the entire linked routines in Main.
ARITHMETIC = {
    'ULMULT': (0x471c, 38,
        'b61ce03df6c67d99d01a5a6591f5b245c45be1fe8c8e61a390170fc8f776723f'),
    'LDIVT': (0x4742, 36,
        '4e3d7e713df7383fc7dde2b74a66f30b0f3a8fdca212a5c2aa2865d0b7d1f9d3'),
    'LMODT': (0x4766, 80,
        '9326d2f0ff92095bb9c8850f04a7859656c47f35d78e1609d4b4f05f2336f4a7'),
}

# Other calls and action pointers for the model and display.
# These prototypes name CD entries outside the coverage count.
# Each tuple gives the CODE number, entry and CODE 0 displacement.
OTHER_ENTRIES = {
    'COPYSTRING': (1, 0x0004, 0x002a),
    'CenterDialog': (1, 0x014e, 0x004a),
    'ShowWarning': (1, 0x05ce, 0x0092),
    'FillWagonList': (1, 0x06dc, 0x00aa),
    'EndSession': (1, 0x081c, 0x00b2),
    'OpenDialog': (1, 0x0aa0, 0x00da),
    'OpenOffscreenPort': (1, 0x0e7e, 0x011a),
    'UNPACKFIELDS': (1, 0x158e, 0x015a),
    'UNPACKRUNS': (1, 0x16be, 0x0162),
    'INDEXDELTAS': (1, 0x1744, 0x016a),
    'QuitApplication': (1, 0x1bb6, 0x017a),
    'ReportError': (1, 0x1e70, 0x018a),
    'ReportFileError': (1, 0x1f00, 0x0192),
    'CustomControl': (1, 0x2488, 0x01d2),
    'SetButtonIcon': (1, 0x25ba, 0x01da),
    'StopEffect': (1, 0x2d56, 0x01fa),
    'PlayEffect': (1, 0x2e9a, 0x0202),
    'StartEffect': (1, 0x2f12, 0x020a),
    'ServiceSound': (1, 0x3022, 0x0212),
    'EffectBusy': (1, 0x3272, 0x0222),
    'TrailAnimation': (1, 0x3880, 0x025a),
    'UnlockDialog': (3, 0x075e, 0x04c2),
    'TrailDialog': (4, 0x01ee, 0x04e2),
    'NoticeAction': (4, 0x0bfa, 0x050a),
    'EventPicture': (4, 0x0dd4, 0x0522),
    'RestoreJourney': (4, 0x1338, 0x0542),
    'SaveJourney': (7, 0x0100, 0x073a),
    'TrailScene': (7, 0x1422, 0x07d2),
    'LandmarkCaption': (7, 0x17a0, 0x07e2),
    'PacePanel': (7, 0x19d4, 0x0802),
    'UnlockScores': (9, 0x0004, 0x0862),
    'LoadScores': (9, 0x0046, 0x086a),
    'LoadConfiguration': (9, 0x013c, 0x0872),
    'LockScores': (9, 0x020a, 0x0882),
    'RefreshScores': (9, 0x0258, 0x088a),
    'WriteScores': (9, 0x03d6, 0x08a2),
    'ResetConfig': (9, 0x0612, 0x08b2),
    'FindService': (9, 0x0b6a, 0x08c2),
    'FieldNumber': (10, 0x131c, 0x0952),
    'UserItem': (10, 0x2fd2, 0x09da),
    'BeginHunt': (14, 0x0004, 0x0b12),
    '_XTOI': (22, 0x0004, 0x0d72),
}


def check_other_entries(resources, entries, targets, stubs):
    for name, (number, start, slot) in OTHER_ENTRIES.items():
        target = number, start
        row = entries[target]
        code = resources['CODE', number][1]
        require(name not in targets and target not in targets.values()
                and row['stub'] == slot and stubs.get(slot) == target,
                f'Wrong call target for {name}')
        if name == 'LandmarkCaption':
            # A dead MOVEQ follows the last branch to the epilogue.
            # Pin the entire interval to MapPanel without giving this
            # uncompiled action any credit.
            require(row.get('reason') == 'gap' and row['site'] == 0x1854
                    and targets['MapPanel'] == (7, 0x1860)
                    and sha256(code[start:0x1860]).hexdigest()
                    == 'aedb57469dc495360a51afd89f216782289f43ee0d2e87cdc3db3855c00d391b',
                    'Wrong landmark caption entry')
        elif name in ('UNPACKFIELDS', 'INDEXDELTAS'):
            # Both routines end in a Pascal return followed by local
            # decoding tables. Pin all bytes up to the next entry.
            if name == 'UNPACKFIELDS':
                site, stop = 0x1626, 0x16be
                digest = 'e6905e9e157a21106b26ee49efbc6ace9675120102a50f19fceaad30c5f23697'
            else:
                site, stop = 0x17ac, 0x17b4
                digest = 'c7ad8f75b231ebbaa879d71bd786eaac8002dcdf8f3884a742b121d334db6e03'
            require(row.get('reason') == 'no adjoining boundary' and row['site'] == site
                    and (1, stop) in entries and sha256(code[start:stop]).hexdigest() == digest,
                    f'Wrong decoder or tables in {name}')
        elif name == 'UNPACKRUNS':
            # The caller's final argument at 8(A6) can be uninitialized.
            # Pin the whole routine, including both literal and repeat
            # loops, to the CD implementation that skips that argument.
            require(row['end'] == 0x1744 and sha256(code[start:0x1744]).hexdigest()
                    == row['sha256']
                    == 'de2d8d872f1a2366e2a595f32a9c917cc37cd17fda0033c73b5bd57d51406d9c',
                    'Wrong fixed-width run decoder')
        elif name == 'UserItem':
            # Unreachable code between the table and the first live
            # case keeps this handler outside the function count.
            require(row.get('reason') == 'gap' and row['site'] == 0x2ffc
                    and row['direct_calls'] == [0x30fe]
                    and targets['ReadDialog'] == (10, 0x3022)
                    and sha256(code[start:0x3022]).hexdigest()
                    == 'dee1dd1b189df108e3550558baf7a681c539a3d18335b8de8e8169588eb5bec0',
                    'Wrong user item entry')
        elif name == 'NoticeAction':
            # The scanner stops at an unreachable instruction before
            # the epilogue. Check only the entry and function prologue.
            require(row.get('reason') == 'gap' and row['site'] == 0x0c54
                    and word(code, start) == 0x4e56 and word(code, start+2) == 0xff00,
                    'Wrong notice action entry')
        else:
            require(sha256(code[start:row['end']]).hexdigest() == row['sha256'],
                    f'Changed callee for {name}')
        targets[name] = target


# Compiler data module order, signed A5 displacement and storage in bytes.
GLOBALS = {
    'appleTalkVersion': (-0x2aa2, 2),
    'processorType': (-0x2aa8, 2),
    'machineType': (-0x2aac, 2),
    'registrationState': (-0x2ac6, 2),
    'alternateCredits': (-0x35ba, 1),
    'creditArea': (-0x35ca, 8),
    'showSystemInfo': (-0x35cc, 2),
    'applicationFile': (-0x35ce, 2),
    'applicationVolume': (-0x35d0, 2),
    'applicationLocked': (-0x35d2, 2),
    'diskLocked': (-0x35d4, 2),
    'applicationName': (-0x36d4, 256),
    'creditSurface': (-0x36dc, 8),
    'creditSource': (-0x36e4, 8),
    'creditDestination': (-0x36ec, 8),
    'creditHeight': (-0x36ee, 2),
    'creditTick': (-0x36f2, 4),
    'setupDialogReleaseError': (-0x3712, 32),
    'setupDialogGetError': (-0x372e, 28),
    'rockX': (-0x19c0, 6),
    'titleFlag': (-0x357e, 1),
    'titleTime': (-0x357c, 4),
    'titleFrames': (-0x3578, 4),
    'titleAnimator': (-0x3574, 164),
    'titleImages': (-0x35b4, 4),
    'titleParameter': (-0x35b6, 2),
    'legendParameter': (-0x35b8, 2),
    'scoreCategory': (-0x2954, 2),
    'legends': (-0x2a9a, 326),
    'healthNoteKey': (-0x2f2c, 4),
    'halfBonus': (-0x2f30, 4),
    'moneyPointsKey': (-0x2f34, 4),
    'freshPointsKey': (-0x2f38, 4),
    'foodPointsKey': (-0x2f3c, 4),
    'bulletPointsKey': (-0x2f40, 4),
    'clothingPointsKey': (-0x2f44, 4),
    'partPointsKey': (-0x2f48, 4),
    'oxenPointsKey': (-0x2f4c, 4),
    'wagonPointsKey': (-0x2f50, 4),
    'oneWagon': (-0x2f54, 4),
    'survivorPointsKey': (-0x2f58, 4),
    'healthKey': (-0x2f5c, 4),
    'firstLeader': (-0x2f28, 2),
    'endingScore': (-0x2f06, 4),
    'occupationBonus': (-0x2f02, 16),
    'raftReported': (-0x1a5e, 1),
    'raftNextTick': (-0x1b18, 4),
    'raftPaused': (-0x20ae, 1),
    'detailedRaft': (-0x1998, 1),
    'probeX': (-0x19ba, 2),
    'rockLimit': (-0x19b8, 2),
    'rockCooldown': (-0x19ca, 2),
    'raftTicks': (-0x1a60, 2),
    'leftImages': (-0x1b24, 4),
    'rightImages': (-0x1b20, 4),
    'raftImages': (-0x1b1c, 4),
    'memberSpace': (-0x1b40, 4),
    'leaderSpace': (-0x1b44, 4),
    'raftPanel': (-0x1b3c, 6),
    'rockActive': (-0x199c, 3),
    'rockSlope': (-0x19a8, 12),
    'rockDrift': (-0x19b4, 12),
    'raftPause': (-0x19b6, 2),
    'rockY': (-0x19c6, 6),
    'rockCount': (-0x19c8, 2),
    'raftBorder': (-0x1b36, 6),
    'raftWater': (-0x1b2a, 6),
    'raftSky': (-0x1b30, 6),
    'paintSky': (-0x1996, 1),
    'raftDirection': (-0x19d0, 2),
    'raftLeft': (-0x19cc, 2),
    'raftWidth': (-0x19ce, 2),
    'rightBank': (-0x1b0c, 4),
    'leftBank': (-0x1b10, 4),
    'raftMasks': (-0x1b14, 4),
    'raftFrames': (-0x1b08, 4),
    'raftAnimator': (-0x1b04, 164),
    'raftDrowned': (-0x1994, 5),
    'raftDamage': (-0x19e8, 24),
    'raftParty': (-0x1a5c, 116),
    'replaceTwo': (-0x210c, 1),
    'replaceOne': (-0x210e, 1),
    'swapColors': (-0x2108, 1),
    'paletteRows': (-0x0a02, 1400),
    'paletteIndex': (-0x048a, 256),
    'paletteCount': (-0x038a, 1),
    'fieldMask': (-0x0268, 16),
    'bytesPerGroup': (-0x0278, 16),
    'fieldsPerGroup': (-0x0288, 16),
    'fieldByte': (-0x0308, 128),
    'fieldShift': (-0x0388, 128),
    'surfaceColor': (-0x34bc, 6),
    'savedScreen': (-0x34b6, 4),
    'savedWorld': (-0x34b2, 4),
    'commandError': (-0x34c6, 10),
    'scriptError': (-0x34d0, 10),
    'systemVersion': (-0x2aaa, 2),
    'colorQuickDraw': (-0x2aa5, 1),
    'imageError': (-0x232e, 14),
    'convertError': (-0x2320, 14),
    'reflectImage': (-0x210a, 1),
    'secondBuffer': (-0x2faa, 4),
    'imageBuffer': (-0x2fa6, 4),
    'hasColorQD': (-0x2f60, 1),
    'preferColor': (-0x2f5e, 1),
    'trackedItem': (-0x314e, 4),
    'trackedPart': (-0x3150, 2),
    'order': (-0x3494, 14),
    'storePercent': (-0x2c50, 18),
    'basePrices': (-0x2c3e, 14),
    'noMore': (-0x349c, 2),
    'orderItem': (-0x3496, 1),
    'orderAmount': (-0x3498, 2),
    'savedAccept': (-0x2f94, 2),
    'savedCancel': (-0x2f96, 2),
    'savedFields': (-0x2f98, 2),
    'savedRestrictEntry': (-0x2f9a, 2),
    'savedDigits': (-0x2f9c, 2),
    'savedDialog': (-0x2fa0, 4),
    'savedButton': (-0x2fa2, 2),
    'activeAccept': (-0x2f88, 2),
    'activeCancel': (-0x2f8a, 2),
    'activeFields': (-0x2f86, 2),
    'activeRestrictEntry': (-0x2f8c, 2),
    'activeDigits': (-0x2f84, 2),
    'activeDialog': (-0x2f90, 4),
    'activeButton': (-0x2f92, 2),
    'pictureRoutine': (-0x2e6e, 10),
    'cacheError': (-0x1f0a, 18),
    'lineError': (-0x1f1c, 18),
    'offsetError': (-0x1f2e, 18),
    'dataError': (-0x1f40, 18),
    'secondQueueError': (-0x1f52, 18),
    'firstQueueError': (-0x1f64, 18),
    'firstQueue': (-0x1dce, 14),
    'secondQueue': (-0x1ddc, 14),
    'activeJournal': (-0x1de0, 4),
    'trailPort': (-0x2a9e, 4),
    'lastDate': (-0x1de4, 4),
    'entryLines': (-0x1de8, 4),
    'totalLines': (-0x1dea, 2),
    'entryOffsets': (-0x1dee, 4),
    'journalData': (-0x1e06, 4),
    'lineOffsets': (-0x1e0a, 4),
    'recordOffsets': (-0x1e0e, 4),
    'journalBar': (-0x1e12, 4),
    'journalPage': (-0x1e16, 4),
    'scrollTick': (-0x1e1a, 4),
    'pendingIndex': (-0x1e1c, 2),
    'pendingHeading': (-0x1e20, 4),
    'visibleCount': (-0x1e22, 2),
    'visibleEntries': (-0x1e26, 4),
    'lineHeight': (-0x1e2c, 2),
    'journalFont': (-0x1e34, 8),
    'journalItem': (-0x1e2a, 4),
    'journalPanel': (-0x1e38, 4),
    'resumedJournal': (-0x2e78, 2),
    'openedJournal': (-0x1e3a, 2),
    'vanishedKey': (-0x1eb4, 4),
    'startingCountKey': (-0x1eb8, 4),
    'startKey': (-0x1ebc, 4),
    'resumedCountKey': (-0x1ec0, 4),
    'resumeKey': (-0x1ec4, 4),
    'stopKey': (-0x1ec8, 4),
    'rationKey': (-0x1ecc, 4),
    'partKey': (-0x1ed0, 4),
    'ownerKey': (-0x1ed4, 4),
    'possessiveEnding': (-0x1ed8, 4),
    'yourWagon': (-0x1ede, 6),
    'pluralKey': (-0x1ee2, 4),
    'oneEnding': (-0x1ee6, 4),
    'membersEnding': (-0x1eea, 4),
    'lossCountKey': (-0x1eee, 4),
    'governmentKey': (-0x1e56, 4),
    'captainKey': (-0x1e5a, 4),
    'speedKey': (-0x1e5e, 4),
    'durationKey': (-0x1e62, 4),
    'crossingKey': (-0x1e66, 4),
    'trainKey': (-0x1e6a, 4),
    'weightKey': (-0x1e6e, 4),
    'ruleKey': (-0x1e94, 4),
    'leaveKey': (-0x1e98, 4),
    'groupKey': (-0x1e9c, 4),
    'paceKey': (-0x1ea0, 4),
    'daysKey': (-0x1ea4, 4),
    'paymentKey': (-0x1e72, 4),
    'requestedKey': (-0x1e76, 4),
    'secondKey': (-0x1e7a, 4),
    'firstKey': (-0x1e7e, 4),
    'emptyTradeLabel': (-0x1e80, 2),
    'itemsKey': (-0x1e90, 4),
    'noteKey': (-0x1e84, 4),
    'numberKey': (-0x1e88, 4),
    'recipientKey': (-0x1e8c, 4),
    'otherKey': (-0x1e3e, 4),
    'localKey': (-0x1e42, 4),
    'personKey': (-0x1e46, 4),
    'wagonKey': (-0x1e4a, 4),
    'companionKey': (-0x1e4e, 4),
    'leaderKey': (-0x1e52, 4),
    'dateEnd': (-0x1ea8, 4),
    'dateComma': (-0x1eac, 4),
    'dateBullet': (-0x1eb0, 4),
    'endMessages': (-0x1dfe, 4),
    'closeRoutine': (-0x2ec6, 12),
    'firstMessage': (-0x1e02, 4),
    'changes': (-0x1dfa, 12),
    'exportVolume': (-0x2e8c, 2),
    'lineBreak': (-0x2eba, 4),
    'nextRoutine': (-0x1ef8, 10),
    'activityDepth': (-0x2b50, 2),
    'filterRoutine': (-0x1c2e, 14),
    'startingCash': (-0x2c2e, 32),
    'journeyNames': (-0x2d26, 128),
    'journeyEnabled': (-0x2d2e, 8),
    'journeyIndex': (-0x1844, 2),
    'editWidth': (-0x2f82, 2),
    'limitEditWidth': (-0x2f80, 2),
    'welcomeStyle': (-0x2e4e, 10),
    'talkSlots': (-0x2ca0, 64),
    'talkList': (-0x0c6e, 4),
    'talkRows': (-0x0c70, 2),
    'recipientCount': (-0x0c4a, 1),
    'recipients': (-0x0c6a, 32),
    'supplySpaces': (-0x0e48, 6),
    'statusSupplies': (-0x0e34, 16),
    'statusMoney': (-0x0e3a, 4),
    'statusOccupation': (-0x0e36, 2),
    'refreshWagon': (-0x0e40, 2),
    'nameDash': (-0x0e4c, 4),
    'memberConditions': (-0x0e24, 10),
    'statusMembers': (-0x0e3e, 2),
    'statusHealth': (-0x0e3c, 2),
    'statusSlot': (-0x0e42, 2),
    'wagonText': (-0x0e1a, 104),
    'talkLine2': (-0x0db2, 32),
    'talkLine1': (-0x0d92, 32),
    'talkPrompt': (-0x0d72, 32),
    'speaker': (-0x0c72, 2),
    'storeMode': (-0x349a, 2),
    'displayedRations': (-0x1fe6, 2),
    'arrivedLandmark': (-0x1fc0, 2),
    'mapMiles': (-0x1fe8, 2),
    'mapPaths': (-0x1fe0, 32),
    'paletteSource': (-0x2212, 4),
    'deathDelay': (-0x2f0c, 2),
    'deathSilent': (-0x2f0e, 2),
    'effectsEnabled': (-0x2ac0, 1),
    'refreshingScene': (-0x0e4e, 1),
    'statusSerial': (-0x0e50, 1),
    'statusBlink': (-0x0e52, 1),
    'displayedWeather': (-0x0e54, 2),
    'thermometerColor': (-0x0e5c, 6),
    'displayedTemperature': (-0x0e56, 2),
    'reportRemaining': (-0x1980, 4),
    'reportInterval': (-0x197c, 4),
    'crossingReported': (-0x1982, 1),
    'crossingDamage': (-0x18a0, 1),
    'previousLandmark': (-0x2b54, 2),
    'riverStep': (-0x18a2, 2),
    'riverTime': (-0x18a6, 4),
    'riverAnimator': (-0x194a, 164),
    'riverImages': (-0x194e, 4),
    'riverMasks': (-0x1956, 4),
    'riverFrames': (-0x1952, 4),
    'riverActive': (-0x1958, 1),
    'displayDevice': (-0x2f68, 4),
    'displayDepth': (-0x2f6a, 2),
    'waitingBounds': (-0x1968, 8),
    'readyBounds': (-0x1960, 8),
    'previousWaiting': (-0x1970, 2),
    'previousReady': (-0x196e, 2),
    'waitingCount': (-0x196c, 2),
    'readyCount': (-0x196a, 2),
    'crossingDeadline': (-0x1974, 4),
    'crossingRoute': (-0x1976, 2),
    'crossingHost': (-0x1978, 1),
    'feetText': (-0x1988, 6),
    'footText': (-0x198e, 6),
    'lossStyle': (-0x2e58, 10),
    'helpStyle': (-0x2e62, 10),
    'crossingCount': (-0x189e, 1),
    'activeEdit': (-0x2f7a, 4),
    'editingItem': (-0x2f7e, 4),
    'displayColor': (-0x2f76, 6),
    'colorDisplay': (-0x2f64, 1),
    'configTick': (-0x33e8, 4),
    'configPending': (-0x33e4, 1),
    'emptyParameter': (-0x1da8, 2),
    'releaseRoutine': (-0x1db4, 12),
    'readRoutine': (-0x1dc0, 12),
    'fruitLandmark': (-0x1c90, 2),
    'badWaterLandmark': (-0x1c8a, 2),
    'grassLandmark': (-0x1c8e, 2),
    'waterLandmark': (-0x1c8c, 2),
    'crossingActive': (-0x1c6a, 2),
    'picturesActive': (-0x1c6c, 1),
    'savedGame': (-0x2ad6, 4),
    'sessionState': (-0x2b52, 2),
    'demonstration': (-0x2abe, 2),
    'alternateBase': (-0x2f1a, 4),
    'pictureBase': (-0x2f16, 4),
    'pictureSound': (-0x2f22, 4),
    'alternateSound': (-0x2f12, 1),
    'pictureFlag': (-0x2f10, 1),
    'secondPicture': (-0x2f1e, 2),
    'pictureSelection': (-0x2f1c, 2),
    'sessionValue': (-0x1b9c, 4),
    'lastTick': (-0x3014, 4),
    'timerCount': (-0x3016, 2),
    'timers': (-0x30d6, 192),
    'actionCount': (-0x2fb0, 2),
    'actionQueue': (-0x3010, 96),
    'displayRoot': (-0x2fae, 4),
    'modelText': (-0x2e84, 4),
    'modelClock': (-0x1c60, 4),
    'listings': (-0x17bc, 2400),
    'lobbyCount': (-0x17be, 1),
    'lobbyTime': (-0x17c2, 4),
    'playerSeen': (-0x1842, 128),
    'lobby': (-0x2b4e, 120),
    'deliveryActive': (-0x1ba0, 1),
    'handlerCount': (-0x1b4e, 2),
    'handlers': (-0x1b96, 72),
    'crossingDeath': (-0x1c92, 1),
    'skipTrade': (-0x0b18, 2),
    'dayTicks': (-0x1c30, 1),
    'legMiles': (-0x2bc6, 68),
    'mapSteps': (-0x2c0e, 68),
    'modelUpdates': (-0x2ad2, 4),
    'receivedParts': (-0x1c38, 8),
    'fragmentSerial': (-0x1c58, 32),
    'incomingGame': (-0x1c5c, 4),
    'pendingCount': (-0x1c62, 2),
    'pendingEvents': (-0x1c66, 4),
    'option584': (-0x2ca6, 1),
    'option583': (-0x2d34, 1),
    'option582': (-0x2ca3, 1),
    'option581': (-0x2ca4, 1),
    'option580': (-0x2ca5, 1),
    'ticksPerDay': (-0x2d35, 1),
    'currentEvent': (-0x1c7a, 14),
    'chosenEvent': (-0x1c88, 14),
    'deathNotice': (-0x1c68, 2),
    'supplyLimits': (-0x2c60, 16),
    'crossingAnimation': (-0x1880, 2),
    'crossingResult': (-0x1882, 2),
    'crossingChoice': (-0x1884, 2),
    'crossing': (-0x189c, 24),
    'localSlot': (-0x2b56, 1),
    'players': (-0x1b98, 1),
    'localMode': (-0x1bae, 2),
    'senderRoute': (-0x2b5a, 2),
    'sender': (-0x2b58, 1),
    'nextSerial': (-0x1b4c, 4),
    'outboxFull': (-0x1b9e, 2),
    'outbox': (-0x1ba8, 4),
    'monthDays': (-0x1c9e, 12),
    'precipitation': (-0x1d2e, 144),
    'temperatures': (-0x1d76, 72),
    'displayGame': (-0x2ace, 4),
    'game': (-0x2aca, 4),
}


# Quickdraw.h declares the SDK-owned qd. InitGraf takes the address
# of thePort, the final four-byte member of this 206-byte record.
QUICKDRAW = -0x024c, 206


def check_globals(resources, modules):
    world = unpack_globals(resources['CODE', 23][1])
    require([m['name'] for m in modules] == list(GLOBALS), 'Wrong MPW data modules')
    end = -len(world)
    for offset, size in sorted([*GLOBALS.values(), QUICKDRAW]):
        require(end <= offset < offset + size <= 0, 'Overlapping or out-of-range A5 storage')
        end = offset + size
    for m in modules:
        name = m['name']
        offset, size = GLOBALS[name]
        require(m['data'] and m['module_flags'] == 9 and m['data_size'] == size
                and not m['labels'] and not m['refs'] and not m['gaps'] and 'size' not in m,
                f'Unexpected data records for {name}')
        initialized = name in ('monthDays', 'precipitation', 'temperatures', 'supplyLimits',
                               'legMiles', 'readRoutine', 'releaseRoutine', 'emptyParameter',
                               'displayDepth', 'displayColor', 'lossStyle', 'helpStyle',
                               'feetText', 'footText',
                               'effectsEnabled', 'thermometerColor', 'previousLandmark',
                               'mapSteps', 'arrivedLandmark', 'speaker',
                               'supplySpaces', 'wagonText', 'nameDash',
                               'welcomeStyle', 'startingCash', 'filterRoutine',
                               'lineBreak', 'nextRoutine', 'closeRoutine',
                               'imageError', 'convertError',
                               'surfaceColor', 'scriptError', 'commandError',
                               'fieldShift', 'fieldByte', 'fieldsPerGroup',
                               'bytesPerGroup', 'fieldMask',
                               'raftSky', 'raftWater', 'raftBorder', 'raftPanel',
                               'probeX', 'leaderSpace', 'memberSpace',
                               'occupationBonus', 'healthKey', 'survivorPointsKey',
                               'oneWagon', 'wagonPointsKey', 'oxenPointsKey',
                               'partPointsKey', 'clothingPointsKey', 'bulletPointsKey',
                               'foodPointsKey', 'freshPointsKey', 'moneyPointsKey',
                               'halfBonus', 'healthNoteKey',
                               'pictureRoutine', 'noMore', 'basePrices', 'storePercent',
                               'firstQueueError', 'secondQueueError', 'dataError',
                               'offsetError', 'lineError', 'cacheError',
                               'vanishedKey', 'startingCountKey', 'startKey', 'resumedCountKey',
                               'resumeKey', 'stopKey', 'rationKey', 'partKey',
                               'ownerKey', 'possessiveEnding', 'yourWagon', 'pluralKey',
                               'oneEnding', 'membersEnding', 'lossCountKey', 'governmentKey',
                               'captainKey', 'speedKey', 'durationKey', 'crossingKey',
                               'trainKey', 'weightKey', 'ruleKey', 'leaveKey',
                               'groupKey', 'paceKey', 'daysKey', 'paymentKey',
                               'requestedKey', 'secondKey', 'firstKey', 'emptyTradeLabel',
                               'itemsKey', 'noteKey', 'numberKey', 'recipientKey',
                               'otherKey', 'localKey', 'personKey', 'wagonKey',
                               'companionKey', 'leaderKey', 'dateEnd', 'dateComma',
                               'dateBullet', 'titleParameter', 'legendParameter',
                               'setupDialogGetError', 'setupDialogReleaseError')
        start = len(world) + offset
        require(len(m['content']) == (size if initialized else 0)
                and (m['content'] or bytes(size)) == world[start:start+size],
                f'Wrong A5 data for {name}')
    # The fifth health label overlaps both Pascal strings and
    # the start of the last conversation parameter. Verify both
    # views of the single 104-byte record against CODE 23.
    base, size = GLOBALS['wagonText']
    require((base, size) == (-0x0e1a, 104) and base + 4 * 16 == -0x0dda
            and world[base:base+64] == bytes(64)
            and world[-0x0dda:-0x0dd4] == b'\x04 to \x00'
            and world[-0x0dd4:-0x0dd2] == bytes(2)
            and world[-0x0dd2:-0x0db2] == bytes(32), 'Wrong wagon text storage')
    # The form has one leader field and four companion fields.
    form = resources['DITL', 9020][1]
    require(word(form, 0) == 15 and all(word(form, 30 + 14*i) == 0x1000 for i in range(5)),
            'Wrong party name fields')
    # Each HVof record is a signed pair of horizontal and vertical
    # offsets. Check the normal and alternate paths at all three forks.
    base, size = GLOBALS['mapSteps']
    normal, alternate = zip(*struct.iter_unpack('>HH', world[base:base+size]))
    paths = (sum(normal[:7]), alternate[7] + alternate[9], sum(normal[7:10]),
             sum(normal[10:14]), alternate[14], sum(normal[14:16]),
             alternate[16], normal[16])
    for resource_id, steps in enumerate(paths, 128):
        require(len(resources['HVof', resource_id][1]) == 2 * steps,
                f'Wrong number of steps in path {resource_id}')
    # Init uses NewPtr for each copy of the model. The incoming buffer
    # holds exactly 32 records. The live models have room for one more.
    init = resources['CODE', 3][1]
    base, size = QUICKDRAW
    require(world[base:base+size] == bytes(size)
            and struct.unpack_from('>HhH', init, 0x0bf8) == (0x486d, base+202, 0xa86e),
            'Wrong QuickDraw storage or InitGraf argument')
    for site, name, size in ((0x0c7e, 'game', 0x1152), (0x0c8a, 'displayGame', 0x1152),
                             (0x0c96, 'savedGame', 0x1152), (0x14e6, 'incomingGame', 0x10de)):
        require(struct.unpack_from('>HIHHh', init, site)
                == (0x203c, size, 0xa11e, 0x2b48, GLOBALS[name][0]),
                f'Wrong model allocation for {name}')
    # Eight six-byte party events fit in the block requested by MOVEQ.
    require(struct.unpack_from('>HHHh', init, 0x14a8)
            == (0x7030, 0xa11e, 0x2b48, GLOBALS['pendingEvents'][0]),
            'Wrong party event allocation')
    # Init requests 18 bytes for the A5 value followed by the VBLTask.
    require(struct.unpack_from('>HHHh', init, 0x152a)
            == (0x7012, 0xa51e, 0x2b48, GLOBALS['modelClock'][0]),
            'Wrong model clock allocation')


def check_river(resources, entries, targets, stubs):
    # The linked functions account for every byte after the four-byte
    # segment header. Enforce that independently of the summed lengths.
    starts = sorted(start for _, number, start in SCOPES if number == 19)
    cursor = 4
    for start in starts:
        require(start == cursor, 'Gap or overlap in River')
        cursor = entries[19, start]['end']
    require(len(starts) == 21 and cursor == len(resources['CODE', 19][1]),
            'Incomplete River segment')

    # Main2 gives the report item its drawing callback. Both the
    # callback and setter have recovered bodies in other segments.
    code = resources['CODE', 4][1]
    require(word(code, 0x24ec) == 0x486d and stubs.get(word(code, 0x24ee)) == targets['DrawCrossingLosses']
            and word(code, 0x24f6) == 0x4ead and stubs.get(word(code, 0x24f8)) == targets['SetItemHandler'],
            'Wrong river loss handler')


def check_entry_calls(resources, targets, stubs):
    # The eight empty segment entries have identical code. Identify
    # each one by the actual Main call and its distinct CODE 0 stub.
    main = resources['CODE', 1][1]
    preloads = ('Display', 'UnPack', 'Model', 'Main2', 'Main3', 'Message', 'Config', 'Animator')
    for i, segment in enumerate(preloads):
        site = 0x17be + 4*i
        target = targets['Load' + segment + 'Segment']
        require(word(main, site) == 0x4ead and stubs.get(word(main, site+2)) == target
                and resources['CODE', target[0]][0] == segment,
                f'Wrong segment preload for {segment}')

    # Init loads two retrace callback addresses. The callbacks are
    # outside the recovered bodies. Check that they actually call
    # the matching workers before counting either worker.
    init = resources['CODE', 3][1]
    for name, load, number, entry, call in (
            ('AdvanceClock', 0x1560, 17, 0x0004, 0x0012),
            ('DispatchMessages', 0x1630, 1, 0x1fd8, 0x1fe6)):
        code = resources['CODE', number][1]
        require(word(init, load) == 0x41ed and stubs.get(word(init, load+2)) == (number, entry)
                and word(code, call) == 0x4eba
                and (number, call+2+struct.unpack_from('>h', code, call+2)[0]) == targets[name],
                f'Wrong retrace callback for {name}')


# A PEA can pass a function address to a dialog control or to the
# display action queue. Check each operand's position and target.
CALLBACKS = {
    ('AboutDialog', 0xae): 'FILTERABOUTDIALOG',
    ('SetupDialog', 0x68): 'ABOUTCAPTION',
    ('LegendsDialog', 0x6c): 'TitleDialog',
    ('LegendsDialog', 0x78): 'TitleDialog',
    ('LegendsDialog', 0xbc): 'TitleDialog',
    ('InitLegends', 0x4a): 'DrawLegends',
    ('InitLegends', 0x62): 'DisplayPicture',
    ('TitleDialog', 0x74): 'TitlePicture',
    ('TitleDialog', 0x118): 'LegendsDialog',
    ('TitleDialog', 0x126): 'LegendsDialog',
    ('TitleDialog', 0x196): 'LegendsDialog',
    ('SetDefaultButton', 0x004e): 'FRAMEDIALOGITEM',
    ('ShowEventPicture', 0x0034): 'EventPicture',
    ('ShowEventPicture', 0x003c): 'EventPicture',
    ('ModelIdle', 0x028e): 'MessageAction',
    ('ModelIdle', 0x0296): 'EndingAction',
    ('ModelIdle', 0x0348): 'MessageAction',
    ('ModelIdle', 0x0350): 'FinalAction',
    ('ModelIdle', 0x038c): 'DeathAction',
    ('ModelIdle', 0x0394): 'NoticeAction',
    ('RiverNotice', 0x004a): 'RiverDialog',
    ('RiverDialog', 0x0152): 'NoCaulking',
    ('RiverDialog', 0x017a): 'NoFerry',
    ('RiverDialog', 0x01be): 'FerryCost',
    ('RiverDialog', 0x0206): 'GuideCost',
    ('RiverDialog', 0x021c): 'RiverHelp',
    ('ShowRiver', 0x0032): 'AnimateRiver',
    ('StartCrossing', 0x015a): 'RiverDialog',
    ('StartCrossing', 0x0162): 'ShowRiver',
    ('StartCrossing', 0x016a): 'CrossingNotice',
    ('StartCrossing', 0x0188): 'RiverDialog',
    ('StartCrossing', 0x0190): 'WaitForCrossing',
    ('WaitForCrossing', 0x01ee): 'WaitForCrossing',
    ('WaitForCrossing', 0x0280): 'ShowRiver',
    ('WaitForCrossing', 0x0288): 'CrossingNotice',
    ('AnimateRiver', 0x0370): 'ShowRiver',
    ('AnimateRiver', 0x0378): 'CrossingNotice',
    ('AnimateRiver', 0x0384): 'EndCrossing',
    ('EndCrossing', 0x00d6): 'DrawCrossingLosses',
    ('EndCrossing', 0x01a0): 'DeathAction',
    ('EndCrossing', 0x01a8): 'NoticeAction',
    ('DrawStatus', 0x017a): 'TrailScene',
    ('DrawStatus', 0x0190): 'TrailScene',
    ('DrawStatus', 0x0198): 'TrailScene',
    ('ShowStatus', 0x0026): 'MonitorStatus',
    ('ShowStatus', 0x0038): 'DisplayPicture',
    ('ShowStatus', 0x0074): 'DisplayPicture',
    ('ShowStatus', 0x00a8): 'DrawThermometer',
    ('DeathAction', 0x0044): 'DisplayPicture',
    ('DeathAction', 0x00ae): 'DeathAction',
    ('DeathAction', 0x00e0): 'DeathAction',
    ('DeathAction', 0x00f4): 'DeathAction',
    ('MapPanel', 0x003a): 'DisplayPicture',
    ('MapPanel', 0x006c): 'UpdateMap',
    ('ContinueAction', 0x004c): 'TravelBlocked',
    ('ContinueAction', 0x0078): 'TimeOutAction',
    ('ResumeTravel', 0x0044): 'ChooseRoute',
    ('ResumeTravel', 0x007c): 'RiverDialog',
    ('ChooseRoute', 0x0104): 'NoTollMoney',
    ('TimeOutAction', 0x0060): 'ContinueAction',
    ('ShowTrail', 0x0022): 'TrailAnimation',
    ('OpenTrail', 0x0022): 'RationsPanel',
    ('OpenTrail', 0x004e): 'ShowTrail',
    ('OpenTrail', 0x0056): 'MapPanel',
    ('OpenTrail', 0x0062): 'MapPanel',
    ('OpenTrail', 0x0070): 'TrailScene',
    ('OpenTrail', 0x007e): 'MapPanel',
    ('OpenTrail', 0x008c): 'TrailScene',
    ('OpenTrail', 0x0094): 'LandmarkCaption',
    ('OpenTrail', 0x00a0): 'ShowTrail',
    ('OpenTrail', 0x00a8): 'MapPanel',
    ('OpenTrail', 0x00b2): 'MessageAction',
    ('OpenTrail', 0x00ba): 'ShowStatus',
    ('OpenTrail', 0x00d4): 'TimeOutAction',
    ('OpenTrail', 0x00e0): 'ContinueAction',
    ('OpenTrail', 0x00ea): 'PacePanel',
    ('ChoosePace', 0x002a): 'PaceHelp',
    ('ChoosePace', 0x005a): 'SamePace',
    ('PaceHelp', 0x0060): 'ChoosePace',
    ('ChooseRations', 0x0028): 'RationsHelp',
    ('ChooseRations', 0x0070): 'SameRations',
    ('RationsHelp', 0x0060): 'ChooseRations',
    ('VisitStore', 0x0054): 'BuySupplies',
    ('VisitStore', 0x0060): 'StoreUnavailable',
    ('StoreUnavailable', 0x0070): 'StoreUnavailable',
    ('RationsPanel', 0x003c): 'DisplayPicture',
    ('RationsPanel', 0x0158): 'TrailDialog',
    ('RationsPanel', 0x0160): 'MessageAction',
    ('RationsPanel', 0x016c): 'ShowTrail',
    ('RationsPanel', 0x0174): 'MessageAction',
    ('RationsPanel', 0x017c): 'WagonStatus',
    ('RationsPanel', 0x018a): 'ChooseRations',
    ('RationsPanel', 0x0192): 'MessageAction',
    ('TalkToTraveler', 0x009c): 'DisplayPicture',
    ('TalkToTraveler', 0x00de): 'DisplayPicture',
    ('BeginTalk', 0x001c): 'TalkOptions',
    ('BeginTalk', 0x003a): 'TalkToTraveler',
    ('BeginTalk', 0x0042): 'TalkToTraveler',
    ('TalkOptions', 0x0060): 'TalkToWagon',
    ('TalkOptions', 0x00a0): 'TalkToTraveler',
    ('WagonStatus', 0x0044): 'ShowOccupation',
    ('WagonStatus', 0x0056): 'ShowSupplies',
    ('WagonStatus', 0x0068): 'ShowPartyHealth',
    ('TalkToWagon', 0x006c): 'WagonList',
    ('TalkToWagon', 0x01bc): 'TalkOptions',
    ('TalkToWagon', 0x021c): 'WriteToWagons',
    ('Welcome', 0x0070): 'Welcome',
    ('Welcome', 0x0078): 'SignUp',
    ('NameRequired', 0x005e): 'NameRequired',
    ('OccupationHelp', 0x0060): 'OccupationHelp',
    ('StartLocalJourney', 0x0118): 'ChooseDeparture',
    ('SignUp', 0x003c): 'PatternItem',
    ('SignUp', 0x0052): 'ChoiceList',
    ('SignUp', 0x0078): 'DisplayPicture',
    ('SignUp', 0x0190): 'OccupationHelp',
    ('SignUp', 0x0334): 'BuySupplies',
    ('SignUp', 0x0340): 'NameRequired',
    ('EnterLobby', 0x0104): 'ReceiveLobby',
    ('EnterLobby', 0x0116): 'Welcome',
    ('MessageAction', 0x004a): 'JournalPanel',
    ('MessageAction', 0x007c): 'ScrollAction',
    ('JournalPanel', 0x0064): 'ReceiveJournal',
    ('Introduction', 0x0040): 'PICTPROC',
    ('NeedFunds', 0x004e): 'NeedFunds',
    ('NeedOxenOrFood', 0x004e): 'NeedOxenOrFood',
    ('StoreHelp', 0x005a): 'StoreHelp',
    ('TooMuch', 0x00e8): 'TooMuch',
    ('BuySupplies', 0x00be): 'StoreField',
    ('BuySupplies', 0x0102): 'DrawStock',
    ('BuySupplies', 0x0114): 'OrderPanel',
    ('BuySupplies', 0x0126): 'DrawPrices',
    ('BuySupplies', 0x01cc): 'DisplayPicture',
    ('BuySupplies', 0x0348): 'StoreHelp',
    ('BuySupplies', 0x03fc): 'NeedOxenOrFood',
    ('BuySupplies', 0x044c): 'NeedFunds',
    ('BuySupplies', 0x04d2): 'TooMuch',
    ('ControlItem', 0x0102): 'CONTROLACTION',
    ('ReadDialog', 0x00ce): 'UserItem',
    ('ReadDialog', 0x00e8): 'ControlItem',
    ('ReadDialog', 0x0106): 'ControlItem',
    ('ReadDialog', 0x0136): 'LabelItem',
    ('ReadDialog', 0x0152): 'EditItem',
    ('ReadDialog', 0x016e): 'IconItem',
    ('ReadDialog', 0x018c): 'PictureItem',
    ('MakeMask', 0x00b0): 'MONOCHROMEINDEX',
    ('BeginRafting', 0x00ba): 'RaftIntro',
    ('CreateRaftMarker', 0x002e): 'UpdateRaftMarker',
    ('SteerRaft', 0x0062): 'SteerRaft',
    ('CreateRaft', 0x0032): 'SteerRaft',
    ('CreateBanks', 0x000a): 'DrawRaftBackground',
    ('CreateBanks', 0x003e): 'SetRaftFrameDelay',
    ('CreateBanks', 0x00b2): 'SetRaftFrameDelay',
    ('RaftIntro', 0x0078): 'RaftDialog',
    ('MoveRock', 0x0362): 'MoveRock',
    ('FinishRafting', 0x00ae): 'RaftLanding',
    ('FinishRafting', 0x00e2): 'RaftDialog',
    ('FinalAction', 0x0068): 'PatternItem',
    ('FinalAction', 0x007a): 'DisplayPicture',
    ('FinalAction', 0x00be): 'FinalAction',
    ('EndingAction', 0x0030): 'RaftLanding',
    ('EndingAction', 0x003c): 'DisplayPicture',
    ('EndingAction', 0x00e6): 'IndividualScorePanel',
    ('TrainScorePanel', 0x0044): 'DrawTrainScore',
    ('TrainScorePanel', 0x005c): 'DrawTrainSummary',
    ('IndividualScorePanel', 0x0032): 'DrawIndividualScore',
    ('IndividualScorePanel', 0x01e0): 'TrainScorePanel',
    ('RaftDialog', 0x002e): 'RaftAction',
    ('CreateRock', 0x0122): 'MoveRock',
}


# MPW uses a nonzero operand to address a field inside an A5 global.
# The packet begins with command and slot bytes, then eight lost-item
# words and five drowning flags. Perishable food is the eighth limit.
# Pin the relative operand sites to distinguish fields of the same object.
FIELD_OFFSETS = {
    ('FILTERABOUTDIALOG', 'creditSource'): {0x72: 4, 0xfa: 4, 0x10a: 4, 0x114: 4},
    ('PrepareCredits', 'creditArea'): {0xcc: 4},
    ('PrepareCredits', 'creditSurface'): {0x106: 4, 0x10c: 4, 0x112: 4},
    ('PrepareCredits', 'creditDestination'): {0x15c: 4},
    ('DrawCreditPanel', 'qd'): {0x7e: 178},
    ('DrawCreditPanel', 'creditSource'): {0x124: 4},
    ('DrawSystemInfo', 'qd'): {0x0e: 202, 0x18: 202, 0x22: 202},
    ('DrawSystemInfo', 'creditArea'): {0x4a: 6, 0x50: 2, 0x62: 4},
    ('TitlePicture', 'qd'): {0x14c: 202},
    ('FinalAction', 'qd'): {0x064: 186},
    ('DrawTrainScore', 'qd'): {0x106: 202},
    ('InsertScore', 'legends'): {0x034: 6, 0x03e: 6, 0x05c: 6, 0x06e: 6, 0x07e: 2},
    ('FindScore', 'legends'): {0x01c: 6, 0x036: 6},
    ('GetScore', 'legends'): {0x022: 6, 0x030: 6},
    ('DeleteScore', 'legends'): {0x038: 6, 0x042: 6},
    ('QualifyingRank', 'legends'): {0x022: 6},
    ('BeginRafting', 'raftDamage'): {0x038: 1},
    ('LoseRaftOxen', 'raftParty'): {0x00e: 70, 0x046: 70, 0x04c: 70},
    ('LoseRaftOxen', 'raftDamage'): {0x030: 2, 0x03a: 2, 0x042: 2, 0x04e: 2},
    ('LoseRaftMembers', 'raftParty'): {0x016: 99, 0x03e: 99, 0x04e: 4, 0x056: 5, 0x060: 4, 0x06c: 99, 0x08c: 99, 0x094: 4},
    ('LoseRaftMembers', 'raftDamage'): {0x034: 18, 0x086: 18},
    ('LoseRaftSupplies', 'raftParty'): {0x016: 70, 0x034: 70},
    ('LoseRaftSupplies', 'raftDamage'): {0x04c: 2},
    ('DrawRaftBackground', 'qd'): {0x016: 194, 0x048: 178, 0x07e: 194, 0x0be: 178},
    ('MoveRock', 'raftDamage'): {0x036: 18, 0x04e: 2, 0x092: 2, 0x0b0: 2, 0x0ce: 2},
    ('MoveRock', 'raftParty'): {0x088: 70, 0x0a6: 70, 0x0c4: 70, 0x0de: 70},
    ('ReportRaftDamage', 'qd'): {0x012: 202, 0x01c: 202, 0x02a: 202, 0x034: 202, 0x05e: 194},
    ('ReportRaftDamage', 'raftDamage'): {0x102: 2, 0x118: 18, 0x18a: 2, 0x1a4: 2, 0x1fe: 18, 0x276: 18},
    ('ReportRaftDamage', 'raftParty'): {0x2a2: 6},
    ('FinishRafting', 'raftDamage'): {0x014: 1, 0x050: 18, 0x080: 2, 0x098: 18},
    ('FinishRafting', 'raftParty'): {0x06e: 70, 0x0a8: 4},
    ('RaftAction', 'qd'): {0x364: 202, 0x4a4: 202},
    ('RaftAction', 'raftParty'): {0x3c0: 4},
    ('BuySupplies', 'lobby'): {0x2e8: 4, 0x366: 4, 0x4ea: 8, 0x518: 4, 0x522: 22},
    ('ControlItem', 'qd'): {0x07e: 202, 0x0a8: 202, 0x120: 202, 0x1e6: 202},
    ('ChoiceList', 'qd'): {0x0f4: 202},
    ('WagonList', 'qd'): {0x0f0: 202, 0x1c4: 202},
    ('ExportMessages', 'changes'): {0x05a: 10},
    ('InitJournalPanel', 'journalFont'): {0x03a: 2, 0x042: 6},
    ('InitJournalPanel', 'firstQueue'): {0x06e: 4},
    ('InitJournalPanel', 'secondQueue'): {0x074: 4},
    ('DrawJournal', 'journalFont'): {0x030: 6},
    ('FollowJournal', 'journalPage'): {0x012: 2},
    ('ClearJournal', 'changes'): {0x010: 4, 0x014: 8},
    ('ClearJournal', 'firstQueue'): {0x024: 4},
    ('ClearJournal', 'secondQueue'): {0x02a: 4},
    ('SaveEntry', 'changes'): {0x060: 10, 0x08c: 10},
    ('SaveEntry', 'endMessages'): {0x06c: 2},
    ('SaveEntry', 'firstMessage'): {0x070: 2},
    ('UpdateJournal', 'firstQueue'): {0x012: 4},
    ('UpdateJournal', 'changes'): {0x018: 10, 0x052: 2, 0x05e: 10, 0x066: 4},
    ('UpdateJournal', 'secondQueue'): {0x03c: 4},
    ('TrimJournal', 'changes'): {0x192: 10, 0x1a2: 2, 0x1a6: 4, 0x1aa: 6, 0x1ae: 8, 0x1ba: 8, 0x1c0: 8},
    ('TrimJournal', 'journalPage'): {0x1c8: 2, 0x1da: 2},
    ('RebuildJournal', 'changes'): {0x04a: 10, 0x054: 10, 0x096: 10},
    ('RebuildJournal', 'firstMessage'): {0x064: 2},
    ('RebuildJournal', 'journalPage'): {0x100: 2},
    ('ScrollAction', 'journalPage'): {0x06a: 2, 0x070: 2},
    ('AppendEntries', 'changes'): {0x01a: 10, 0x1c4: 6, 0x1ca: 6, 0x1ce: 8, 0x1dc: 8, 0x228: 2, 0x22c: 6},
    ('AppendEntries', 'journalPage'): {0x0ac: 2, 0x0c8: 2, 0x0d6: 2, 0x1d4: 2, 0x20e: 2},
    ('JournalPanel', 'journalPage'): {0x1b4: 2, 0x1c0: 2},
    ('InitMessagePanel', 'firstQueue'): {0x02a: 8},
    ('InitMessagePanel', 'secondQueue'): {0x052: 8},
    ('EnterLobby', 'lobby'): {0x074: 24},
    ('ReceiveLobby', 'lobby'): {0x230: 24, 0x262: 24},
    ('TalkOptions', 'wagonText'): {0x05c: 72},
    ('DrawPartyHealth', 'qd'): {0x046: 202, 0x050: 202, 0x05e: 202, 0x068: 202},
    ('TalkToWagon', 'wagonText'): {0x0d6: 72, 0x1ae: 72, 0x1d6: 64},
    ('WriteToWagons', 'wagonText'): {0x060: 72, 0x136: 70},
    ('StartLocalJourney', 'lobby'): {0x094: 8, 0x0aa: 4},
    ('SignUp', 'qd'): {0x038: 178},
    ('SignUp', 'lobby'): {0x0dc: 1, 0x1aa: 1, 0x20a: 40, 0x222: 2,
                          0x27a: 40, 0x286: 2, 0x292: 2, 0x298: 1, 0x2a8: 8, 0x2cc: 1,
                          0x2d8: 4, 0x2dc: 4, 0x2f2: 24},
    ('DrawOccupation', 'qd'): {0x046: 202, 0x050: 202, 0x05e: 202, 0x068: 202},
    ('DrawSupplies', 'qd'): {0x05a: 202, 0x064: 202, 0x072: 202, 0x07c: 202},
    ('DrawStatusHeading', 'qd'): {0x058: 202},
    ('DrawStatus', 'qd'): {0x03c: 202, 0x046: 202, 0x054: 202},
    ('MonitorStatus', 'modelUpdates'): {0x0ac: 3},
    ('DrawImage', 'qd'): {0x110: 202, 0x146: 202},
    ('UseItemStyle', 'qd'): {0x026: 202, 0x02e: 202, 0x03c: 202, 0x046: 202},
    ('StartCrossing', 'crossing'): {0x12e: 2, 0x140: 18},
    ('DrawWagonCounts', 'qd'): {0x00e: 202},
    ('WaitForCrossing', 'waitingBounds'): {0x0f4: 8, 0x1ca: 8, 0x21a: 8, 0x250: 8},
    ('WaitForCrossing', 'readyBounds'): {0x0fc: 8, 0x1d2: 8, 0x222: 8, 0x258: 8},
    ('DrawCrossingLosses', 'crossing'): {0x072: 2, 0x088: 18, 0x0f4: 2, 0x10c: 2, 0x148: 18, 0x19c: 18},
    ('AnimateRiver', 'riverAnimator'): {0x26c: 148},
    ('ModelIdle', 'chosenEvent'): {
        0x9da: 6, 0xa74: 1, 0xa82: 6, 0xa88: 2, 0xaa0: 1,
    },
    ('ModelIdle', 'currentEvent'): {
        0x3ea: 6, 0x3ee: 1, 0x3f2: 2, 0x3f6: 8, 0x412: 4, 0x4d8: 6, 0x4e4: 6,
        0x4f0: 6, 0x4f8: 6, 0x500: 10, 0x530: 6, 0x538: 6, 0x544: 6, 0x54c: 6,
        0x558: 6, 0x560: 6, 0x566: 8, 0x56e: 10, 0x578: 6, 0x5b0: 8, 0x5b8: 8,
        0x5c0: 8, 0x5c8: 8, 0x5d0: 8, 0x5d8: 10, 0x5e0: 6, 0x5e8: 10, 0x5ee: 3,
        0x5f8: 6, 0x600: 10, 0x606: 3, 0x62c: 6, 0x634: 6, 0x676: 6, 0x67e: 6,
        0x686: 6, 0x68e: 6, 0x696: 6, 0x69e: 6, 0x6a6: 10, 0x6b4: 6, 0x6bc: 6,
        0x6c4: 10, 0x6d2: 6, 0x6da: 6, 0x6e2: 10, 0x6f0: 6, 0x6fc: 6, 0x704: 6,
        0x70c: 10, 0x71a: 6, 0x722: 6, 0x72a: 10, 0x738: 6, 0x740: 6, 0x748: 10,
        0x756: 6, 0x75e: 6, 0x766: 10, 0x77a: 6, 0x782: 6, 0x78a: 10, 0x79a: 6,
        0x7a6: 6, 0x7b2: 6, 0x7ba: 6, 0x7c2: 10, 0x7cc: 6, 0x7d2: 8, 0x7da: 10,
        0x7e0: 3, 0x7ea: 6, 0x7f4: 6, 0x7fc: 10, 0x806: 6, 0x80c: 8, 0x814: 10,
        0x81a: 3, 0x824: 6, 0x82c: 10, 0x832: 3, 0x866: 6, 0x872: 6, 0x87a: 6,
        0x882: 10, 0x888: 2, 0x8b2: 6, 0x8ba: 6, 0x8c2: 10, 0x8c8: 2, 0x8f2: 6,
        0x8fe: 6, 0x906: 6, 0x90e: 10, 0x914: 2, 0x93a: 6, 0x942: 10, 0x948: 2,
        0x952: 6, 0x95a: 10, 0x968: 6, 0x970: 6, 0x978: 10, 0x984: 6, 0x98c: 6,
        0x994: 10, 0x9a6: 6, 0x9ae: 6, 0x9b6: 10, 0x9c4: 6, 0x9cc: 10, 0x9f6: 6,
        0x9fe: 4, 0xa7a: 2,
    },
    ('TravelDay', 'chosenEvent'): {0x10: 6, 0x14: 1},
    ('TravelDay', 'currentEvent'): {0x1a: 6, 0x1e: 1},
    ('LoseOxen', 'crossing'): {0x5e: 2, 0x68: 2, 0x70: 2, 0x7c: 2},
    ('LosePeople', 'crossing'): {0x60: 18, 0x9a: 18},
    ('LoseSupplies', 'crossing'): {0x7e: 2},
    ('SendCrossingLosses', 'crossing'): {0x40: 1, 0x78: 18},
    ('GatherFruit', 'supplyLimits'): {0x0e: 14, 0x24: 14, 0x32: 14},
}


# For a move between globals both operands have relocations. Pin the
# second operand, instruction, source and destination at each site.
GLOBAL_MOVES = {
    ('BeginRafting', 0x038): (0x1b6d, 'localSlot', 'raftDamage'),
    ('LoseRaftOxen', 0x04e): (0x3b6d, 'raftParty', 'raftDamage'),
    ('FinishRafting', 0x014): (0x1b6d, 'localSlot', 'raftDamage'),
    ('SaveDialogKeys', 0x008): (0x2b6d, 'activeDialog', 'savedDialog'),
    ('SaveDialogKeys', 0x00e): (0x3b6d, 'activeButton', 'savedButton'),
    ('SaveDialogKeys', 0x014): (0x3b6d, 'activeAccept', 'savedAccept'),
    ('SaveDialogKeys', 0x01a): (0x3b6d, 'activeCancel', 'savedCancel'),
    ('SaveDialogKeys', 0x020): (0x3b6d, 'activeFields', 'savedFields'),
    ('SaveDialogKeys', 0x026): (0x3b6d, 'activeRestrictEntry', 'savedRestrictEntry'),
    ('SaveDialogKeys', 0x02c): (0x3b6d, 'activeDigits', 'savedDigits'),
    ('RestoreDialogKeys', 0x008): (0x2b6d, 'savedDialog', 'activeDialog'),
    ('RestoreDialogKeys', 0x00e): (0x3b6d, 'savedButton', 'activeButton'),
    ('RestoreDialogKeys', 0x014): (0x3b6d, 'savedAccept', 'activeAccept'),
    ('RestoreDialogKeys', 0x01a): (0x3b6d, 'savedCancel', 'activeCancel'),
    ('RestoreDialogKeys', 0x020): (0x3b6d, 'savedFields', 'activeFields'),
    ('RestoreDialogKeys', 0x026): (0x3b6d, 'savedRestrictEntry', 'activeRestrictEntry'),
    ('RestoreDialogKeys', 0x02c): (0x3b6d, 'savedDigits', 'activeDigits'),
    ('InitJournalPanel', 0x06e): (0x2b6d, 'firstQueue', 'firstQueue'),
    ('InitJournalPanel', 0x074): (0x2b6d, 'secondQueue', 'secondQueue'),
    ('ClearJournal', 0x008): (0x2b6d, 'firstMessage', 'endMessages'),
    ('ClearJournal', 0x024): (0x2b6d, 'firstQueue', 'firstQueue'),
    ('ClearJournal', 0x02a): (0x2b6d, 'secondQueue', 'secondQueue'),
    ('RebuildJournal', 0x02c): (0x2b6d, 'journalData', 'firstMessage'),
    ('RebuildJournal', 0x032): (0x2b6d, 'recordOffsets', 'entryOffsets'),
    ('RebuildJournal', 0x038): (0x2b6d, 'lineOffsets', 'entryLines'),
    ('SignUp', 0x320): (0x2b6d, 'lobbyTime', 'playerSeen'),
    ('MonitorStatus', 0x0ae): (0x1b6d, 'modelUpdates', 'statusSerial'),
    ('SendCrossingLosses', 0x040): (0x1b6d, 'localSlot', 'crossing'),
    ('WaitForCrossing', 0x136): (0x3b6d, 'readyCount', 'previousReady'),
    ('WaitForCrossing', 0x13c): (0x3b6d, 'waitingCount', 'previousWaiting'),
    ('WaitForCrossing', 0x240): (0x3b6d, 'readyCount', 'previousReady'),
    ('WaitForCrossing', 0x246): (0x3b6d, 'waitingCount', 'previousWaiting'),
}


def compare_body(module, actual, number, start, entries, targets, stubs):
    """Check local calls, the original CODE 0 jump table and A5 data operands."""
    name = module['name']
    body = module['content']
    require(len(body) == len(actual), f'Wrong extent for {name}')
    cursor = 0
    local = cross = callbacks = data_refs = 0
    for offset, flags, symbol, other in sorted(module['refs']):
        require(other is None and (symbol in targets or symbol in GLOBALS or symbol == 'qd') and offset % 2 == 0
                and cursor <= offset <= len(body)-2,
                f'Unexpected reference in {name} at {offset:#x}')
        if cursor == offset:
            move = GLOBAL_MOVES.get((name, offset))
            require(move and word(body, offset-4) == move[0] and symbol == move[2]
                    and (offset-2, 0x90, move[1], None) in module['refs'],
                    f'Unexpected adjacent reference in {name}')
        if symbol in GLOBALS or symbol == 'qd':
            # The linker changes only the A5 displacement. Check the
            # entire prefix, including any immediate source operand.
            addend = FIELD_OFFSETS.get((name, symbol), {}).get(offset, 0)
            base, size = QUICKDRAW if symbol == 'qd' else GLOBALS[symbol]
            # To pass a Rect by value, MPW loads its end address into
            # A0 and pushes its two longs with predecrement addressing.
            if addend == size:
                require(name == 'WaitForCrossing' and symbol in ('waitingBounds', 'readyBounds')
                        and word(body, offset-2) == 0x41ed
                        and word(body, offset+2) == word(body, offset+4) == 0x2f20,
                        'Wrong rectangle argument')
            require(flags == 0x90 and word(body, offset) == addend <= size
                    and body[cursor:offset] == actual[cursor:offset]
                    and struct.unpack_from('>h', actual, offset)[0] == base + addend,
                    f'Wrong data reference in {name} to {symbol} at {offset:#x}')
            data_refs += 1
            cursor = offset + 2
            continue
        require(word(body, offset) == 0, f'Nonzero call or callback addend in {name}')
        opcode = offset - 2
        site = start + opcode
        target = targets[symbol]
        require(body[cursor:opcode] == actual[cursor:opcode], f'Wrong code in {name}')
        instruction = word(body, opcode)
        linked = word(actual, opcode)
        operand = word(actual, offset)
        if flags == 0x90:
            # These handlers go into an item or the animator's
            # background field. Other sites pass them with PEA.
            load = (name == 'ReadDialog' or
                    (name, offset, symbol) == ('CreateBanks', 0x0a, 'DrawRaftBackground') or
                    (name, offset, symbol) == ('MessageAction', 0x7c, 'ScrollAction'))
            operation = 0x41ed if load else 0x486d
            require(CALLBACKS.get((name, offset)) == symbol
                    and instruction == linked == operation and stubs.get(operand) == target,
                    f'Incorrect callback in {name}')
            callbacks += 1
        else:
            require(flags == 0x10 and instruction == 0x4eba, f'Expected JSR in {name}')
            if target[0] == number:
                # A local JSR displacement is relative to the operand address.
                delta = struct.unpack_from('>h', actual, offset)[0]
                require(linked == instruction and site+2+delta == target[1]
                        and site in entries[target]['direct_calls'],
                        f'Wrong call from {name} to {symbol} at {site:#x}')
                local += 1
            else:
                # Across resources MPW Link selects JSR d16(A5).
                require(linked == 0x4ead and stubs.get(operand) == target,
                        f'Wrong jump table call from {name} to {symbol} at {site:#x}')
                cross += 1
        cursor = offset + 2
    require(body[cursor:] == actual[cursor:], f'Wrong body for {name}')
    return local, cross, callbacks, data_refs


def check_contiguous_segments(resources, entries, targets, stubs):
    # About, Attract, Export and Startup each run from the segment header
    # to the resource end. Private routines have no A5 slot.
    private = {
        targets['PrepareCredits']: [0x007a],
        targets['DrawAboutDialog']: [0x01ae, 0x0272],
        targets['DrawCreditPanel']: [0x010e, 0x04d4],
        targets['DrawKilobytes']: [0x091a, 0x095a, 0x098e],
        targets['DrawSystemLabel']: [0x0756, 0x07e0, 0x0852, 0x08c6, 0x0900, 0x093a, 0x097a],
        targets['DrawSystemInfo']: [0x05ec],
        targets['DecodeAboutString']: [0x0a12, 0x0a1c, 0x0a26, 0x0a30, 0x0b04],
        targets['InitLegends']: [0x004e],
        targets['ExportError']: [0x02b2],
    }
    for number, base, count in ((2, 0x0460, 7), (5, 0x0660, 4),
                                (12, 0x0aa8, 7), (20, 0x0cf0, 10)):
        data = resources['CODE', number][1]
        require(struct.unpack_from('>HH', data) == (base, count),
                f'Wrong CODE {number} header')
        cursor, exported = 4, 0
        for target in sorted(addr for addr in targets.values() if addr[0] == number):
            row = entries[target]
            require(target[1] == cursor, f'Gap in CODE {number}')
            if target in private:
                require(row['stub'] is None and row['direct_calls'] == private[target],
                        f'Wrong local call in CODE {number} at {cursor:#x}')
            else:
                slot = base + 0x22 + 8*exported
                require(row['stub'] == slot and stubs.get(slot) == target,
                        f'Wrong CODE {number} slot at {cursor:#x}')
                exported += 1
            cursor = row['end']
        require(exported == count and cursor == len(data), f'Wrong CODE {number} extent')

    # The panel uses styled credits, two sets of labels and a modal filter.
    for key, digest in (
            (('DITL', 2001), '31e10f1b2381edc3d70393a8d8e47f2ac12ddf9a1ef71de635b63cd2c92aea47'),
            (('TEXT', 200), '29d0012f9c960de37c33fda5200fa5b61ffb22aa337580809cb91951fc666a72'),
            (('styl', 200), 'ef4210d049a1713dd24c818338db6331e472c925df0e4e69be80e7812ae17a8b'),
            (('STR#', 2112), 'f70423237b21d5f164f4c6bf45467784244994b252182b0cce004c33ead3edac'),
            (('STR#', 2113), '22bdf79bcc035734dd97e20337f7a9e32bfca452fe94c56cc2e7f68f1563a72b')):
        require(sha256(resources[key][1]).hexdigest() == digest,
                f'Changed About resource {key}')

    # The first item is the title picture or legends panel. Buttons 2
    # and 3 retain their identity across both layouts.
    for number, count in ((9000, 3), (9010, 10)):
        form = resources['DITL', number][1]
        buttons = form[28:39] + form[52:70]
        require(word(form, 0) + 1 == count and sha256(buttons).hexdigest() ==
                'd1374f528b52ef43f3874c731c9fb6319875fc8c50a7fda2577efeeb396e1add',
                f'Wrong DITL {number}')


def check_scores(resources, entries, targets, stubs):
    # Ending contains seven callbacks and three routines with local callers.
    ending = resources['CODE', 11][1]
    require(struct.unpack_from('>HH', ending) == (0x0a70, 7), 'Wrong Ending header')
    cursor, slot = 4, 0x0a92
    local = {'TrainScore': 2, 'WagonScore': 3, 'DrawRightAligned': 36}
    for name in ('FinalAction', 'EndingAction', 'TrainScore', 'WagonScore',
                 'DrawRightAligned', 'DrawIndividualScore', 'DrawTrainScore',
                 'DrawTrainSummary', 'TrainScorePanel', 'IndividualScorePanel'):
        target = targets[name]
        row = entries[target]
        require(target == (11, cursor), f'Gap in Ending at {name}')
        if name in local:
            require(row['stub'] is None and len(row['direct_calls']) == local[name],
                    f'Wrong local calls to {name}')
        else:
            require(row['stub'] == slot and stubs.get(slot) == target,
                    f'Wrong Ending slot for {name}')
            slot += 8
        cursor = row['end']
    require(cursor == len(ending) == 0x1678 and slot == 0x0aca, 'Incomplete Ending segment')

    # The two Lists of Legends use the same ten Main2 routines.
    cursor, slot = 0x1c34, 0x0572
    for name in ('InsertScore', 'SaveScores', 'ReadScores', 'FindScore', 'GetScore',
                 'ScoreCount', 'OpenScoreFile', 'DeleteScore', 'RemoveScore', 'QualifyingRank'):
        target = targets[name]
        row = entries[target]
        require(target == (4, cursor), f'Gap in Main2 score routines at {name}')
        if name == 'FindScore':
            require(row['stub'] is None and row['direct_calls'] == [0x1e50],
                    'Wrong FindScore caller')
        else:
            require(row['stub'] == slot and stubs.get(slot) == target,
                    f'Wrong score slot for {name}')
            slot += 8
        cursor = row['end']
    require(cursor == 0x1ec0 and slot == 0x05ba, 'Incomplete score routines')

    # The individual dialogs and text tables supply the displayed units.
    for key, digest in (
        (('DITL', 9090), '26ae32eafc2e046bcc7836a5d0370ed7fed6d7f5cd6fd0509aec8386bec83875'),
        (('DITL', 9100), '516647c4340c2b0942c6405b681ad63b6f95bb81a860f2718a705cb8ff2f3b7a'),
        (('DITL', 9130), '713b73b8cce4b8b2b5914d3ff59c67d09a21bbc2246712d5209aa5311677878e'),
        (('DITL', 9150), '9ffd4dbf1e52d7593af32a2e71a865ebb0ea53a2dbebabe98bf565a9b9280078'),
        (('STR#', 3000), '93190629a889f0a71ebbacef64d4b67dca3a562d18923fd6857c22b4b0e40d9a'),
        (('STR#', 3004), 'bd11d9e860e39b936c5b18a0c132a9a17473f389a471a56578005b062a4210de'),
        (('STR#', 3005), '97f673f4c448ddb9babf4d0c81385b22bf3e34305866938fa308d46171029bd2'),
        (('STR#', 3007), '66e81412336b573aff3ec257ba44a58687addd536c4b7cfaaed09ed2bc0fa782'),
        (('STR#', 3014), '674b382532f46e87d47d3f98741bf075d41de1aebc6a84fc19d6cc824d051744'),
    ):
        require(sha256(resources[key][1]).hexdigest() == digest, f'Wrong Ending resource {key}')


def compare(obj, resources, rows):
    require(obj[4:19] == b'\x03\x00\x00\x0fCVers=3.2.4', 'Expected MPW C 3.2.4')
    modules = read_object(obj)
    check_globals(resources, modules[len(SCOPES):])
    entries = {(r['resource'], r['start']): r for r in rows if r['kind'] == 'CODE'}
    targets = {name: (number, start) for name, number, start in SCOPES}
    require(len(set(targets.values())) == len(targets) == len(SCOPES), 'Duplicate MPW scope')
    stubs = jump_table(resources)
    check_entry_calls(resources, targets, stubs)
    check_river(resources, entries, targets, stubs)
    check_contiguous_segments(resources, entries, targets, stubs)
    check_scores(resources, entries, targets, stubs)
    # Nine public entries and the private line-total drawing routine
    # fill the Buy segment. Preserve the two incoming calls to DrawOrder.
    code = resources['CODE', 8][1]
    require(struct.unpack_from('>HH', code) == (0x07f8, 9), 'Wrong Buy header')
    functions = sorted(t for t in targets.values() if t[0] == 8)
    require(len(functions) == 10 and functions[0] == targets['BuySupplies'],
            'Wrong Buy entries')
    cursor = 4
    slot = 0x081a
    for target in functions:
        row = entries[target]
        require(cursor == target[1], 'Gap in Buy')
        if target == targets['DrawOrder']:
            require(row['stub'] is None and row['direct_calls'] == [0x07c0, 0x07cc],
                    'Wrong DrawOrder calls')
        else:
            require(row['stub'] == slot and stubs.get(slot) == target,
                    f'Wrong Buy slot at {cursor:#x}')
            slot += 8
        cursor = row['end']
    require(slot == 0x0862 and cursor == len(code) == 0x0d48, 'Incomplete Buy segment')
    require(sha256(resources['DITL', 9030][1]).hexdigest()
            == '21762d1add72f89eaf4f9ba41a5368b8d47f4aabed850b08f2543a72f663415e',
            'Wrong store items')
    # The Game menu and the user item in dialog 2050 are the only
    # public entry points. All four local workers lie in the same range.
    code = resources['CODE', 13][1]
    require(struct.unpack_from('>HH', code) == (0x0ae0, 2), 'Wrong Game header')
    menu_slots = {'GameMenu': 0x0b02, 'PICTPROC': 0x0b0a}
    cursor = 4
    for name in ('GameMenu', 'PageButtons', 'Introduction', 'PICTPROC',
                 'SetDialogControls', 'ToggleSound'):
        target = targets[name]
        row = entries[target]
        require(target == (13, cursor) and row['stub'] == menu_slots.get(name),
                f'Wrong Game boundary or stub for {name}')
        if name in menu_slots:
            require(stubs.get(menu_slots[name]) == target, f'Wrong Game slot for {name}')
        cursor = row['end']
    require(cursor == len(code) == 0x028c, 'Incomplete Game segment')
    require(sha256(resources['MENU', 1003][1]).hexdigest()
            == '5075c63e56fb70ed89d5c95994b3ac48d5cea5d9b8c561961f981a851b04d470'
            and sha256(resources['DITL', 2050][1]).hexdigest()
            == '7ccf4ba1bd36da8ee36fc1cfe8026b90506fe2ed48b66eccb2c4727c5abb27b9',
            'Wrong Game menu or Introduction items')
    # Message has ten jump-table slots. The local journal workers
    # lie between the sixth and seventh slots and after the last.
    code = resources['CODE', 15][1]
    require(struct.unpack_from('>HH', code) == (0x0b38, 10), 'Wrong Message header')
    functions = sorted(t for t in targets.values() if t[0] == 15)
    require(len(functions) == 38, 'Wrong Message entry count')
    cursor = 4
    slot = 0x0b5a
    for target in functions:
        row = entries[target]
        require(cursor == target[1], 'Gap in Message')
        if row['stub'] is not None:
            require(row['stub'] == slot and stubs.get(slot) == target,
                    f'Wrong Message slot at {cursor:#x}')
            slot += 8
        cursor = row['end']
    require(slot == 0x0baa and cursor == len(code), 'Incomplete Message segment')
    # The last 17 Message functions cover the journal dispatcher,
    # record traversal, templates and layout up to the resource end.
    cursor = 0x14ac
    journal = sorted(addr for addr in targets.values() if addr[0] == 15 and addr[1] >= cursor)
    require(len(journal) == 17 and targets['FormatMessage'] == journal[0]
            and targets['WrapMessage'] == journal[-1], 'Wrong journal range')
    for target in journal:
        require(target[1] == cursor, 'Gap in journal formatting code')
        cursor = entries[target]['end']
    require(cursor == len(resources['CODE', 15][1]) == 0x301a, 'Wrong journal end')
    # All 31 functions before the row transfers and the final segment
    # loader are now accounted for, including all 18 jump-table slots.
    code = resources['CODE', 6][1]
    require(struct.unpack_from('>HH', code) == (0x0680, 18), 'Wrong Animator header')
    functions = sorted(t for t in targets.values() if t[0] == 6)
    require(len(functions) == 32 and functions[-1] == targets['LoadAnimatorSegment'],
            'Wrong Animator entries')
    cursor, slot = 4, 0x06a2
    for target in functions:
        if target == functions[-1]:
            require(cursor == 0x184e and target[1] == 0x3a38, 'Wrong Animator boundaries')
            cursor = target[1]
        require(target[1] == cursor, 'Gap in Animator')
        row = entries[target]
        if row['stub'] is not None:
            require(row['stub'] == slot and stubs.get(slot) == target,
                    f'Wrong Animator slot at {cursor:#x}')
            slot += 8
        cursor = row['end']
    require(slot == 0x0732 and cursor == len(code) == 0x3a40, 'Wrong Animator end')
    # Low-level transfers have indirect jumps or a shared entry. Pin the
    # complete intervening CD range without claiming those bytes as C.
    transfers = (
        ('MASKROWS', 0x184e, 0x2aaa, 'indirect jump', 0x189c, [0x16f8],
         '2ceb20577f0784d955feafa95024dc22d566b64c2e694fba0d59c33b807b2f48'),
        ('COPYROWS', 0x2aaa, 0x323e, 'indirect jump', 0x2af8, [0x1840],
         '38d365973e8ef065ab7db4a86f9ae55ef3fa0ddb2dde2e783d35f3ce00bfdc6e'),
        ('TRANSFERBITS', 0x323e, 0x3760, 'indirect jump', 0x3516,
         [0x10e6, 0x1102, 0x116e, 0x118c, 0x1264, 0x1280, 0x12ec, 0x130a,
          0x13d6, 0x13f2, 0x145e, 0x147c, 0x1734, 0x177e, 0x1828],
         'f0bf51da598b21d8f0b863c6f56203c57f01d4828a8c9b17198d401213a15c8d'),
        ('CLEARBACKGROUND', 0x3760, 0x3a38, 'gap', 0x3764, [0x101a],
         'cb19191ef554d0caf66c2a120abf142fd40362b3677e187fa23b3062731cfdca'),
    )
    for name, start, stop, reason, site, calls, digest in transfers:
        row = entries[6, start]
        require(row.get('reason') == reason and row['site'] == site
                and row['stub'] is None and row['direct_calls'] == calls
                and (6, start) not in targets.values()
                and sha256(code[start:stop]).hexdigest() == digest,
                f'Wrong Animator transfer for {name}')
        targets[name] = (6, start)
    require(sha256(resources['Scpt', 5310][1]).hexdigest()
            == '24f81e795dea8872d5fbe75cf8d1365b7a64c3be744742905d6a3d0f151f146d',
            'Wrong river animation script')
    # The two public entries and three private helpers fill UnPack.
    code = resources['CODE', 21][1]
    require(struct.unpack_from('>HH', code) == (0x0d40, 2), 'Wrong UnPack header')
    functions = sorted(t for t in targets.values() if t[0] == 21)
    require(functions == [targets[name] for name in ('LoadUnPackSegment', 'UnpackImage',
            'ExpandSigned', 'ApplyDeltas', 'UnpackBlocks')], 'Wrong UnPack entries')
    cursor = 4
    for target, slot in zip(functions, (0x0d62, 0x0d6a, None, None, None)):
        row = entries[target]
        require(target[1] == cursor and row['stub'] == slot
                and (slot is None or stubs.get(slot) == target)
                and sha256(code[cursor:row['end']]).hexdigest() == row['sha256'],
                f'Wrong UnPack span at {cursor:#x}')
        cursor = row['end']
    require(cursor == len(code) == 0x0b5e, 'Incomplete UnPack segment')
    # Main uses the same lookup tables as the C signed decoder,
    # with byte indices instead of words and no unused width-zero row.
    main = resources['CODE', 1][1]
    world = unpack_globals(resources['CODE', 23][1])
    def unpack_table(name):
        address, size = GLOBALS[name]
        return world[address:address+size]

    masks = unpack_table('fieldMask')
    shifts = unpack_table('fieldShift')[16:]
    positions = unpack_table('fieldByte')[16:]
    require(masks[::2] == bytes(8) and shifts[::2] == positions[::2] == bytes(56)
            and masks[1::2] == main[0x1626:0x162e] == main[0x17ac:0x17b4]
            and unpack_table('bytesPerGroup') == main[0x162e:0x163e]
            and unpack_table('fieldsPerGroup') == main[0x163e:0x164e]
            and positions[1::2] == main[0x164e:0x1686]
            and shifts[1::2] == main[0x1686:0x16be], 'UnPack and Main tables differ')
    # All four run calls push D5 and then replace it with the result.
    for site in (0x0186, 0x02f2, 0x041a, 0x06a2):
        require(struct.unpack_from('>4H', code, site-2) == (0x3f05, 0x4ead, 0x0162, 0x3a1f),
                'Wrong UnpackRuns argument or return')
    check_other_entries(resources, entries, targets, stubs)
    # Keep the original slot checks as these twenty-one callees move into
    # the set of fully recompiled bodies.
    for name, slot in (('DeathAction', 0x0512), ('EndCrossing', 0x05fa),
                       ('OpenImages', 0x0a52), ('LoadFrames', 0x0a6a),
                       ('OpenTrail', 0x080a), ('RationsPanel', 0x07da),
                       ('ShowPartyHealth', 0x0622), ('WagonStatus', 0x062a),
                       ('TalkToWagon', 0x0652), ('APPENDSTRING', 0x00ea),
                       ('BuySupplies', 0x081a), ('PatternItem', 0x09a2),
                       ('WagonList', 0x09ba), ('ChoiceList', 0x09ca),
                       ('PictureClick', 0x0a02), ('SetItemText', 0x0a22),
                       ('SelectItemText', 0x0a2a), ('SetDialogKeys', 0x095a), ('ClearDialogKeys', 0x0962),
                       ('FormatMessage', 0x0b8a), ('AppendSupply', 0x0ba2)):
        target = targets[name]
        require(entries[target]['stub'] == slot and stubs.get(slot) == target,
                f'Wrong call target for {name}')
    # Verify each jump slot in Raft and both callbacks at the landing.
    code = resources['CODE', 18][1]
    require(struct.unpack_from('>HH', code) == (0x0c40, 9) and len(code) == 0x1d0c,
            'Wrong Raft segment')
    for name, slot in (('BeginRafting', 0x0c62), ('RaftIntro', 0x0c6a),
                       ('RaftDialog', 0x0c72), ('RaftAction', 0x0c7a),
                       ('UpdateRaftMarker', 0x0c82), ('SteerRaft', 0x0c8a),
                       ('SetRaftFrameDelay', 0x0c92), ('MoveRock', 0x0c9a),
                       ('DrawRaftBackground', 0x0ca2), ('FinishRafting', 0x05da),
                       ('RaftLanding', 0x0812)):
        target = targets[name]
        require(entries[target]['stub'] == slot and stubs.get(slot) == target,
                f'Wrong rafting target for {name}')
    # The compiler retains the final return even though all paths
    # leave the switch first. The two literal pools immediately follow RTS.
    require(entries[targets['RaftDialog']]['unreachable'] == [0x01b2, 0x01b4],
            'Wrong RaftDialog return')
    rock = entries[targets['CreateRock']]
    require(rock['stub'] is None and rock['direct_calls'] == [0x03ee, 0x05d0],
            'Wrong CreateRock callers')
    for name, pool, stop in (('UpdateRaftMarker', 0x0c72, 0x0cae),
                             ('CreateRock', 0x10a0, 0x10aa)):
        row = entries[targets[name]]
        require(row['code_end'] == pool and row['end'] == stop
                and row['extended_literals'] == list(range(pool, stop, 10)),
                f'Wrong extended constants in {name}')
    cursor = 4
    for target in sorted(t for t in targets.values() if t[0] == 18):
        require(target[1] == cursor, f'Gap in Raft at {cursor:#x}')
        cursor = entries[target]['end']
    require(cursor == len(code), 'Incomplete Raft segment')
    for key, digest in (
            (('DITL', 9200), 'd9619a31544f02623188b258fca105cd4722de6e07a7330479c2c59d4137fc9a'),
            (('DITL', 9201), '358dc0e22525edbc68097f28fac9f00831c6296b74eb4a56dd886e201cce0631'),
            (('DITL', 9202), 'b063defd5519dac0aff591a0a4d7a6af1a298d8b41d4608cb42a0edb7cb68df2'),
            (('STR#', 3021), '55c337242bccfed5e3c726ad44f626e3d17f2fb1a80a5989b146d9b21f9cb6c4'),
            (('STR#', 3026), '77f4d8f87586b691677d7e403ef35e71ee2090f25e61471582a2ddca183d9f87')):
        require(sha256(resources[key][1]).hexdigest() == digest,
                f'Changed rafting resource {key}')
    # The local image reader has no CODE 0 entry. Its Pascal error
    # string and the two incoming JSR sites identify the callee.
    display = resources['CODE', 10][1]
    reader = entries[10, 0x4176]
    world = unpack_globals(resources['CODE', 23][1])
    require(reader['stub'] is None and reader['direct_calls'] == [0x3e5c, 0x3e96]
            and sha256(display[0x4176:reader['end']]).hexdigest() == reader['sha256']
            and struct.unpack_from('>Hh', display, 0x41e4) == (0x486d, -0x232e)
            and world[-0x232e:-0x2321] == b'\x0cImagToBitMap'
            and targets['ImagToBitMap'] == (10, 0x4176), 'Wrong ImagToBitMap entry')
    # Verify the original local callees without giving them source credit.
    row = entries[10, 0x3b52]
    require(row['stub'] is None and row['direct_calls'] == [0x435a, 0x448e]
            and row['end'] == 0x3d5e
            and sha256(display[0x3b52:0x3d5e]).hexdigest()
            == '67920da95da36379406b393c9441b0e756375d5855e510047b644ab21f32ac98'
            and (10, 0x3b52) not in targets.values(), 'Wrong ReflectRows entry')
    targets['ReflectRows'] = (10, 0x3b52)
    row = entries[10, 0x4640]
    require(row['stub'] is None and row['direct_calls'] == [0x45a8, 0x45d4]
            and row['end'] == 0x46c8
            and sha256(display[0x4640:0x46c8]).hexdigest()
            == 'b3b05234047c28bfdfe6f4ae24f562928301e7946f059539c343ea5ffb8c5ddd'
            and (10, 0x4640) not in targets.values(), 'Wrong ReducePixels entry')
    targets['ReducePixels'] = (10, 0x4640)
    # SelectField calls the local TextEdit event handler. Verify the
    # original range, callers and body without crediting this callee.
    field = entries[10, 0x0c96]
    require(field['stub'] is None and field['end'] == 0x1188
            and field['direct_calls'] == [0x1392, 0x1d30, 0x1dd2, 0x1f16, 0x1f4a, 0x1f6c,
                                          0x267e, 0x2686, 0x26b4, 0x2706, 0x2768, 0x3272]
            and sha256(display[0x0c96:0x1188]).hexdigest()
            == 'b67c9e078cdd69d9b41590b45d664022da51b324018d8af7f6f2f924756c5499'
            and (10, 0x0c96) not in targets.values(), 'Wrong edit handler')
    targets['EditField'] = (10, 0x0c96)
    main = resources['CODE', 1][1]
    # Main's three Pascal string wrappers call the same local
    # editing routine. It has no jump slot and receives no credit.
    edit = entries[1, 0x0022]
    require(edit['stub'] is None and edit['direct_calls'] == [0x0bca, 0x0cd4, 0x0d08]
            and edit['end'] == 0x00b0 and (1, 0x0022) not in targets.values()
            and sha256(main[0x0022:0x00b0]).hexdigest()
            == '338940e9ed01f616872e83b396319797040be6fd4ded92270431775c40bcc97b',
            'Wrong string editor')
    targets['EDITSTRING'] = (1, 0x0022)
    for name, (start, size, digest) in INTERFACE.items():
        body = main[start:start+size]
        require(sha256(body).hexdigest() == digest and main.count(body) == 1
                and name not in targets and (1, start) not in targets.values(),
                f'Wrong SDK function {name}')
        targets[name] = (1, start)
    # Interface323.o places one relocation at byte 18 in StringToNum.
    # Its JMP must enter EXIT8, the shared NumToString return sequence.
    # Check both sides of the relocation without crediting any SDK bytes.
    entry = entries[1, 0x5600]
    prefix = main[0x5600:0x5612]
    require(entry.get('reason') == 'shared branch' and entry['stub'] == 0x03f2
            and stubs.get(0x03f2) == (1, 0x5600) and main.count(prefix) == 1
            and sha256(prefix).hexdigest()
            == '48087b80fd7612b73ab9bc91a87eaf6486dc8e58d1cd49716bf6f3c42ebc4d3a'
            and 0x5612 + struct.unpack_from('>h', main, 0x5612)[0]
            == targets['NUMTOSTRING'][1] + 12 == 0x5620
            and (1, 0x5600) not in targets.values(), 'Wrong StringToNum or EXIT8')
    targets['STRINGTONUM'] = (1, 0x5600)
    for name, (start, size, digest) in ARITHMETIC.items():
        body = main[start:start+size]
        target = (1, start+8)
        require(sha256(body).hexdigest() == digest and main.count(body) == 1
                and target in stubs.values() and name not in targets and target not in targets.values(),
                f'Wrong runtime function {name}')
        targets[name] = target
    raw_count = raw_size = resolved_count = resolved_size = 0
    local = cross = callbacks = data_refs = 0
    for module, (name, number, start) in zip(modules, SCOPES):
        segment, data = resources['CODE', number]
        row = entries[number, start]
        require(module['name'] == name and module['segment'] == segment == row['segment'],
                f'Wrong module or segment for {name}')
        require(not module['data'] and not module['labels'] and not module['gaps']
                and 'size' not in module, f'Unexpected records for {name}')
        require('end' in row and row['size'] == len(module['content']), f'Wrong span for {name}')
        direct, via_stub, pointers, accesses = compare_body(
            module, data[start:row['end']], number, start, entries, targets, stubs)
        if module['refs']:
            resolved_count += 1
            resolved_size += row['size']
            local += direct
            cross += via_stub
            callbacks += pointers
            data_refs += accesses
        else:
            raw_count += 1
            raw_size += row['size']
    require((raw_count, raw_size) == (83, 6382), 'Incorrect relocation-free coverage')
    require((resolved_count, resolved_size) == (382, 98834), 'Incorrect resolved coverage')
    require((local, cross, callbacks, data_refs) == (669, 1290, 168, 2574), 'Incorrect MPW reference counts')
    return raw_count, raw_size, resolved_count, resolved_size, local, cross, callbacks, data_refs


def self_test(obj, resources, rows):
    def damaged(data, at):
        return data[:at] + bytes([data[at] ^ 1]) + data[at+1:]

    # EncodeAboutString has a single direct call to DecodeAboutString.
    modules = read_object(obj)
    decoder, encoder = modules[:2]
    raft, = (m for m in modules if m['name'] == 'SetRaftFrameDelay')
    raft_end = obj.index(raft['content']) + len(raft['content']) - 1
    operand, = [i for i, _, _, _ in encoder['refs']]
    site = obj.index(encoder['content']) + operand
    # The symbol reference record names the callee by its dictionary ID.
    reference = struct.pack('>BBHHH', 9, 0x10, 8, decoder['dictionary_id'], operand)
    record = obj.index(reference)
    wrong_target = obj[:record+4] + encoder['dictionary_id'].to_bytes(2, 'big') + obj[record+6:]
    # An unresolved dictionary index must fail even without the object hash check.
    sdk_index = obj.index(b'GETHANDLESIZE') - 3
    missing = obj[:sdk_index] + (65535).to_bytes(2, 'big') + obj[sdk_index+2:]
    temperatures, = (m for m in modules if m['name'] == 'temperatures')
    record_header = struct.pack('>BBHH', 5, 9, temperatures['dictionary_id'], 72)
    table = obj.index(record_header)
    # A valid global name at an incorrect location must also be rejected.
    days, = (m for m in modules if m['name'] == 'monthDays')
    data_ref = obj.index(struct.pack('>BBHHH', 9, 0x90, 8, days['dictionary_id'], 8))
    wrong_global = obj[:data_ref+4] + temperatures['dictionary_id'].to_bytes(2, 'big') + obj[data_ref+6:]
    # Exercise both packet field offsets and a table field. Also damage
    # a payload byte in the newly recovered supply limits.
    def damage_operand(name, pos):
        module, = (m for m in modules if m['name'] == name)
        # A long body can span two MPW content records. For an
        # operand in the first, locate the unique prefix through it.
        body = module['content']
        if body not in obj:
            prefix = body[:pos+1]
            require(obj.count(prefix) == 1, f'Ambiguous content in {name}')
            return damaged(obj, obj.index(prefix) + pos)
        return damaged(obj, obj.index(body) + pos)
    # Alter an alternate route and the repair call in the command switch.
    # Test a cross-segment call, a local call and two table operands.
    # Check both idle entry calls, two action pointers, a field
    # addend, the party notice switch and the error routine name.
    # Check the two shallow-water branches, a callback, the QuickDraw
    # port, two adjacent operands, a rectangle copy, a sprite mask,
    # the drowning flags and the initialized singular depth unit.
    # Check a status label, the low byte of the long serial and the
    # destination of its adjacent move, two callbacks and palette data.
    # Alter the first cutoff, a map switch branch, both kinds of
    # calls, the mileage comparison and the map update callback.
    # Check the message sender, repair check, two action pointers,
    # a local call and the five-dollar toll in cents.
    # Check the pace callback, style, ration choice, event detail,
    # store action, ration icon, speaker index and conversation prompt.
    # Test currency formatting, the occupation port, the supply
    # quantity and callback, and both sides of wagon messaging.
    # Alter the fifth cached name's boundary and both views of
    # the conversation strings, then check the registration form,
    # occupation funds, local journey and starting weather.
    # Exercise startup callbacks, journal boundaries and visibility,
    # all three recovered names and the export error branch.
    # Change the local edit call, captain prefix, line layout,
    # template fields, event jump table and four journal cases.
    # Change both forms of callback, the journal queue, index,
    # scroll and cache logic, error name, initialization and drawing.
    # Probe the Introduction handler, menu, saved key bindings,
    # field navigation, store callbacks and both price tables.
    # Cover the two purchase paths, store totals and UI callbacks,
    # the DITL loader, parameter expansion and the control action.
    # Verify the lookup, unpackers, palette and allocation paths.
    # Cover both surface formats, script and callback dispatch, old
    # and new poses, the frame mask and the clipped transfer calls.
    # Cover both dispatch tables, signed fields, index wrapping,
    # palette reuse and the fixed-width decoder calls.
    # Cover raft controls, both collision paths, loss reports and arrival.
    # Exercise all Ending and Main2 score routines, the fixed-point
    # occupation multipliers and the data references to the score list.
    # Exercise both title callbacks, the unused switch branch, the rank
    # divisor, the frame loop and the QuickDraw port reference.
    # Test the unreachable return, slot access, drift factor and all
    # six extended-precision constants that guide the marker.
    # Test the About filter, pixel row, style height, clipping, memory
    # display, registration record, caption callback and error text.
    for changed in (damage_operand('AboutDialog', 0xaf), damage_operand('FILTERABOUTDIALOG', 0x73),
                    damage_operand('PrepareCredits', 0x107), damage_operand('DrawAboutDialog', 0x23),
                    damage_operand('DrawCreditPanel', 0x7f), damage_operand('DrawKilobytes', 0x15),
                    damage_operand('DrawSystemLabel', 0x1b), damage_operand('DrawSystemInfo', 0x51),
                    damage_operand('SaveRegistration', 0x79), damage_operand('ABOUTCAPTION', 0x43),
                    damage_operand('SetupDialog', 0x69), damage_operand('setupDialogGetError', 2),
                    damage_operand('RaftDialog', 0x57), damage_operand('RaftDialog', 0x2f),
                    damage_operand('CreateRock', 0xe3), damage_operand('CreateRock', 0x1a1),
                    damage_operand('CreateRock', 0x123), damage_operand('UpdateRaftMarker', 0xc1),
                    damage_operand('UpdateRaftMarker', 0x4fb), damage_operand('UpdateRaftMarker', 0x505),
                    damage_operand('UpdateRaftMarker', 0x50f), damage_operand('UpdateRaftMarker', 0x519),
                    damage_operand('UpdateRaftMarker', 0x523), damage_operand('UpdateRaftMarker', 0x52d),
                    damage_operand('LegendsDialog', 0x6d), damage_operand('DrawLegends', 0x3d),
                    damage_operand('DrawLegends', 0x165), damage_operand('InitLegends', 0x9f),
                    damage_operand('TitleDialog', 0x75), damage_operand('TitlePicture', 0x14d),
                    damage_operand('FinalAction', 0x65), damage_operand('EndingAction', 0xe7),
                    damage_operand('TrainScore', 0x15), damage_operand('WagonScore', 0x81),
                    damage_operand('DrawIndividualScore', 0xe7), damage_operand('DrawTrainScore', 0x107),
                    damage_operand('DrawTrainSummary', 0xc1), damage_operand('TrainScorePanel', 0x45),
                    damage_operand('IndividualScorePanel', 0x33), damage_operand('occupationBonus', 1),
                    damage_operand('InsertScore', 0x35), damage_operand('SaveScores', 0x13),
                    damage_operand('ReadScores', 0x19), damage_operand('FindScore', 0x27),
                    damage_operand('GetScore', 0x3b), damage_operand('ScoreCount', 7),
                    damage_operand('OpenScoreFile', 0x17), damage_operand('DeleteScore', 0x43),
                    damage_operand('RemoveScore', 0x11), damage_operand('QualifyingRank', 0x23),
                    damage_operand('BeginRafting', 0x75), damage_operand('RaftIntro', 0x63),
                    damage_operand('RaftAction', 0x2a9), damage_operand('CreateRaftMarker', 0x39),
                    damage_operand('CreateRaft', 0x35), damage_operand('SteerRaft', 0x2b),
                    damage_operand('CreateBanks', 0x0b), damage_operand('RockHitsRaft', 0x181),
                    damage_operand('MoveRock', 0x65), damage_operand('MoveRock', 0x221),
                    damage_operand('DrawRaftBackground', 0x6b), damage_operand('LoseRaftOxen', 0x29),
                    damage_operand('LoseRaftMembers', 0x55), damage_operand('LoseRaftSupplies', 0x33),
                    damage_operand('ReportRaftDamage', 0x2a1), damage_operand('FinishRafting', 0x39),
                    damage_operand('RaftLanding', 0x97), damage_operand('raftWater', 5),
                    damage_operand('UnpackImage', 0x99), damage_operand('UnpackImage', 0x4b9),
                    damage_operand('UnpackImage', 0x179), damage_operand('UnpackImage', 0x735),
                    damage_operand('ExpandSigned', 0x75), damage_operand('ApplyDeltas', 0x85),
                    damage_operand('fieldShift', 51), damage_operand('fieldByte', 59),
                    damage_operand('fieldsPerGroup', 7), damage_operand('bytesPerGroup', 11),
                    damage_operand('fieldMask', 15), damage_operand('UnpackImage', 0x879),
                    damage_operand('InitAnimator', 0x0b), damage_operand('ResetSurface', 0x0d),
                    damage_operand('StepAnimator', 0x3f), damage_operand('StepAnimator', 0xf3),
                    damage_operand('MakeMask', 0xb1), damage_operand('ShiftSprite', 0x43),
                    damage_operand('OpenSurface', 0x10d), damage_operand('SurfaceMap', 0xd),
                    damage_operand('Scriptor', 0x127), damage_operand('Scriptor', 0x2ef),
                    damage_operand('scriptError', 4), damage_operand('commandError', 6),
                    damage_operand('DrawSprites', 0x163), damage_operand('DrawSprites', 0x499),
                    damage_operand('MaskPixels', 0xff), damage_operand('CopyPixels', 0x13d),
                    damage_operand('imageError', 4), damage_operand('convertError', 6),
                    damage_operand('ImagToBitMap', 0x43), damage_operand('PMap256To16', 0x33),
                    damage_operand('ReadPixMap', 0xd7), damage_operand('ReadBitMap', 0xc7),
                    damage_operand('FreeImageBuffers', 7), damage_operand('ReadPixMap', 0x12f),
                    damage_operand('BuySupplies', 0x115), damage_operand('BuySupplies', 0x3bd),
                    damage_operand('BuySupplies', 0x4b7), damage_operand('BuySupplies', 0x5fe),
                    damage_operand('OrderPanel', 0x93), damage_operand('OrderPanel', 0xc5),
                    damage_operand('PictureClick', 0x11), damage_operand('ReplaceParameters', 0x1b),
                    damage_operand('SetItemText', 0x25), damage_operand('IconItem', 0x58),
                    damage_operand('EditItem', 0x91), damage_operand('PictureItem', 0x53),
                    damage_operand('ReadDialog', 0xcf), damage_operand('ReadDialog', 0x107),
                    damage_operand('ControlItem', 0x103), damage_operand('CONTROLACTION', 0x1b),
                    damage_operand('WagonList', 0xa5), damage_operand('ChooseDisplay', 0x95),
                    damage_operand('PICTPROC', 0x41), damage_operand('Introduction', 0x41),
                    damage_operand('GameMenu', 0x15), damage_operand('ToggleSound', 0x0d),
                    damage_operand('pictureRoutine', 3), damage_operand('ClearDialogKeys', 0x25),
                    damage_operand('SaveDialogKeys', 0x09), damage_operand('SetDialogKeys', 0x85),
                    damage_operand('FrameDefault', 0x2f), damage_operand('PreviousField', 0x27),
                    damage_operand('PressButton', 0x39), damage_operand('SelectField', 0x13),
                    damage_operand('StoreHelp', 0x5b), damage_operand('TooMuch', 0x7b),
                    damage_operand('basePrices', 7), damage_operand('storePercent', 4),
                    damage_operand('MessageAction', 0x7d), damage_operand('JournalPanel', 0x65),
                    damage_operand('SaveEntry', 0x25), damage_operand('ReceiveJournal', 0x37),
                    damage_operand('TrimJournal', 0x55), damage_operand('ScrollJournal', 0xc9),
                    damage_operand('AppendEntries', 0x17), damage_operand('ReadEntry', 0x66),
                    damage_operand('firstQueueError', 4), damage_operand('InitJournalPanel', 8),
                    damage_operand('InitMessagePanel', 0x14), damage_operand('DrawJournal', 0x35),
                    damage_operand('APPENDSTRING', 0x17), damage_operand('LeaderName', 0x27),
                    damage_operand('WrapMessage', 0x37), damage_operand('dateBullet', 1),
                    damage_operand('InsertMember', 0x2b), damage_operand('otherKey', 2),
                    damage_operand('JournalNote', 0x69), damage_operand('JournalTrade', 0x37),
                    damage_operand('JournalProposal', 0x71), damage_operand('FormatMessage', 0xb7),
                    damage_operand('JournalEvent', 0x139), damage_operand('JournalDecision', 0x4d),
                    damage_operand('JournalSupplies', 0x35), damage_operand('lossCountKey', 2),
                    damage_operand('AppendSupply', 0x3f), damage_operand('EnterLobby', 0x105), damage_operand('ReceiveLobby', 0x145),
                    damage_operand('filterRoutine', 3), damage_operand('InitJournal', 0x47),
                    damage_operand('closeRoutine', 2), damage_operand('nextRoutine', 2),
                    damage_operand('lineBreak', 1), damage_operand('NextMsg', 0x29),
                    damage_operand('SkipMessage', 0x31), damage_operand('AppendJournal', 0x47),
                    damage_operand('ExportMessages', 0x51), damage_operand('OpenExport', 0x41),
                    damage_operand('WriteExport', 0x4d), damage_operand('wagonText', 63), damage_operand('wagonText', 70),
                    damage_operand('wagonText', 72), damage_operand('DrawPartyHealth', 0x9f),
                    damage_operand('ShowPartyHealth', 0xcf), damage_operand('TalkToWagon', 0x1d7),
                    damage_operand('WriteToWagons', 0x137), damage_operand('SignUp', 0x39),
                    damage_operand('startingCash', 1), damage_operand('StartLocalJourney', 0x119),
                    damage_operand('ChooseDeparture', 0x67), damage_operand('FormatMoney', 0x33), damage_operand('DrawOccupation', 0x47),
                    damage_operand('DrawSupplies', 0xc5), damage_operand('WagonStatus', 0x57),
                    damage_operand('TalkToWagon', 0x6d), damage_operand('WriteToWagons', 0x91),
                    damage_operand('supplySpaces', 4), damage_operand('wagonText', 67),
                    damage_operand('ChoosePace', 0x2b), damage_operand('PaceHelp', 0x4b),
                    damage_operand('ChooseRations', 0x35), damage_operand('ChangeRations', 0x43),
                    damage_operand('VisitStore', 0x55), damage_operand('RationsPanel', 0x9b),
                    damage_operand('BeginTalk', 0x29), damage_operand('TalkOptions', 0x4d),
                    damage_operand('BroadcastTrailAction', 0x49), damage_operand('ContinueAction', 0x45),
                    damage_operand('ResumeTravel', 0x45), damage_operand('ChooseRoute', 0x105),
                    damage_operand('ChooseRoute', 0x141), damage_operand('TimeOutAction', 0x49),
                    damage_operand('mapSteps', 0x1f), damage_operand('CountMapSteps', 0x49),
                    damage_operand('MapProgress', 0x5d), damage_operand('MapProgress', 0x8f),
                    damage_operand('UpdateMap', 0x4d), damage_operand('MapPanel', 0x6d),
                    damage_operand('MonitorStatus', 0xad), damage_operand('MonitorStatus', 0xaf),
                    damage_operand('DrawStatus', 0x85), damage_operand('DrawStatus', 0x17b),
                    damage_operand('EndCrossing', 0x1a1), damage_operand('ShowStatus', 0x27),
                    damage_operand('thermometerColor', 3), damage_operand('DrawImage', 0x11b),
                    damage_operand('RiverDialog', 0x14d), damage_operand('RiverDialog', 0x175),
                    damage_operand('RiverDialog', 0x153), damage_operand('UseItemStyle', 0x27),
                    damage_operand('WaitForCrossing', 0x135), damage_operand('WaitForCrossing', 0x137),
                    damage_operand('WaitForCrossing', 0xf5), damage_operand('AnimateRiver', 0x137),
                    damage_operand('DrawCrossingLosses', 0x89), damage_operand('footText', 2),
                    damage_operand('ServiceIdle', 0x0b), damage_operand('CheckConfigTimeout', 0x27),
                    damage_operand('ShowEventPicture', 0x35), damage_operand('ModelIdle', 0x395),
                    damage_operand('ModelIdle', 0x9ff), damage_operand('ModelIdle', 0x42b),
                    damage_operand('releaseRoutine', 2), damage_operand('AdvanceClock', 0x1b), damage_operand('CloseAction', 0x3f),
                    damage_operand('DispatchMessages', 0x0b), damage_operand('UpdateLobby', 0x0f),
                    damage_operand('legMiles', 0x1f), damage_operand('ReceiveCommand', 0x1d9),
                    damage_operand('TravelDay', 0x11), damage_operand('TravelDay', 0x1f),
                    damage_operand('ReceiveModel', 0x31), damage_operand('AcceptSender', 0x05),
                    damage_operand('LosePeople', 0x61), damage_operand('SendCrossingLosses', 0x41),
                    damage_operand('GatherFruit', 0x0f), damage_operand('supplyLimits', 0x0f),
                    missing, damaged(obj, 18), damaged(obj, obj.index(b'ShowSprite')),
                    damaged(obj, obj.index(b'Animator')), damaged(obj, obj.index(b'PTRTOHAND')+8),
                    damaged(obj, obj.index(b'ULMULT')),
                    damaged(obj, raft_end), damaged(obj, site), damaged(obj, record+1),
                    wrong_target, damaged(obj, table+5), damaged(obj, obj.index(temperatures['content'])),
                    damaged(obj, data_ref+1), wrong_global):
        try:
            compare(changed, resources, rows)
        except ValueError:
            continue
        raise ValueError('Accepted changed MPW object')
    # Include a compiled flag test and the second of three direct calls
    # in Main's SelectRadioButton, in addition to the sprite and About.
    # Also check an A5 call opcode, a call operand, the frame callback,
    # UnlinkSprite's CODE 0 stub offset and all four SDK callee bodies.
    # Exercise runtime labels, queue and calendar data displacements,
    # the two pointer assignments and each of the three initializers.
    # Check the first switch target in CrossRiver, two packet fields,
    # a limit reference and the local call from RandomEvents to Illness.
    # Check the two additional allocations, the daily temperature
    # cutoff, the heavy snow amount and the serial comparison.
    # Exercise the command table entries for trade and crossing
    # losses, plus the A5 reference to the alternate distances.
    # Check a preload body, its Main call and stub, the clock allocation,
    # both callback paths and the VRemove trap in CloseModel.
    # Exercise the idle processor's caller, SDK routine, deferred
    # calls, notice action slot and entry, model allocation, local
    # session value store and shortcut through the priority switch.
    # Check both depth cutoffs, warning and loss slots, the InitGraf port,
    # NumToString, a dialog helper, the wait coordinates and a mask.
    # Include the local image reader, weather refresh, thermometer,
    # picture event table and a callback from the report dialog.
    # Check the map's callback, alternate-table lookup, switch, timer,
    # path drawing and shortcut arithmetic against the original addresses.
    # Verify both directions of the button change, the crossing callback,
    # the route bit, toll deduction and the new animation callback.
    # The landmark caption remains a callee only. Exercise the gap,
    # the OpenTrail slot and the local map-to-trail call.
    # Include the local pace call, model command, two dialog labels,
    # store eligibility and mode, left panel slot and both talk actions.
    # Check the local occupation call, the supplies text, status
    # handler, recipient selection, message header and original slots.
    # Check health and conversation references, the status slot,
    # the four-companion loop, tick copy and the initial weather.
    # Pin both complete segments, a startup slot and the five
    # unrelocated file routines from the MPW interface library.
    # Check the shared string editor, the three original jump
    # slots and the branches, calls and layout of journal entries.
    # Test Message as a complete segment, from its header and
    # entry points to the allocations in the separate Init segment.
    # Check the Game header and both jump targets, TextEdit handler
    # and its caller, dialog state transfers and store notices.
    # Also exercise the Buy boundary, the shared EXIT8 transfer,
    # the user-item gap and the installed display handlers.
    # Test the image type, record lookup and direct and jump-table calls.
    # Mutate the Animator header, jumps, script, masks and transfers.
    # Mutate the UnPack header, calls, CD-only routines and local tables.
    # Check the Raft callbacks, both CreateRock callers and the two literal pools.
    # Check the Ending header, both ends of the two ranges of jump
    # slots, score arithmetic, drawing and list maintenance.
    for number, pos in ((2, 0x0003), (2, 0x0019), (2, 0x02af), (2, 0x03ed),
                        (2, 0x055f), (2, 0x090f), (2, 0x09cb), (2, 0x0b9d),
                        (2, 0x0c27), (2, 0x0c4f), (1, 0x4935), (1, 0x4a2f),
                        (1, 0x4c51), (0, 16+0x482-0x22), (0, 16+0x4b2-0x22),
                        (18, 0x083f), (0, 16+0xd72-0x22), (22, 0x0005),
                        (18, 0x0c99), (18, 0x0ca3), (18, 0x0cad), (18, 0x10a9),
                        (5, 0x0003), (5, 0x004f), (5, 0x011f), (5, 0x0247),
                        (5, 0x0357), (5, 0x03ef), (5, 0x0673),
                        (0, 16+0x682-0x22), (0, 16+0x69a-0x22), (4, 0x133b),
                        (11, 0x0003), (11, 0x0243), (11, 0x02b7), (11, 0x0319),
                        (11, 0x0ab7), (11, 0x0e0f), (11, 0x136b), (11, 0x1537),
                        (0, 16+0xa92-0x22), (0, 16+0xac2-0x22),
                        (4, 0x1c45), (4, 0x1dd7), (4, 0x1e53), (4, 0x1e81),
                        (0, 16+0x572-0x22), (0, 16+0x5b2-0x22),
                        (18, 0x0003), (18, 0x01b3), (18, 0x01f1), (18, 0x03f1),
                        (18, 0x05d3), (18, 0x0c73), (18, 0x0df7), (18, 0x10a1),
                        (18, 0x14bd), (18, 0x1723), (18, 0x1c19), (4, 0x2167),
                        (7, 0x2437), (0, 16+0xc62-0x22), (0, 16+0xc72-0x22),
                        (0, 16+0xc7a-0x22), (0, 16+0xc82-0x22), (0, 16+0x812-0x22),
                        (21, 0x0003), (21, 0x0185), (21, 0x02f5), (21, 0x041f),
                        (21, 0x06a1), (1, 0x1599), (1, 0x1629), (1, 0x16e3),
                        (1, 0x1705), (1, 0x171d), (1, 0x1735), (1, 0x17af),
                        (0, 16+0x15a-0x22), (0, 16+0x162-0x22), (0, 16+0x16a-0x22),
                        (6, 0x0003), (0, 16+0x6fa-0x22), (6, 0x007b), (6, 0x023f),
                        (6, 0x08f5), (6, 0x0915), (6, 0x0bf3), (6, 0x0db9),
                        (6, 0x0ed5), (6, 0x10e7), (6, 0x16fb), (6, 0x1843),
                        (6, 0x189d), (6, 0x2af9), (6, 0x3517), (6, 0x3765),
                        (10, 0x418f), (10, 0x41d9), (10, 0x4327), (10, 0x446b),
                        (10, 0x45ab), (10, 0x464f), (10, 0x3b99), (0, 16+0xd6a-0x22),
                        (8, 0x0003), (8, 0x03c1), (8, 0x05bd), (8, 0x07c3),
                        (0, 16+0x81a-0x22), (0, 16+0x832-0x22), (1, 0x5607), (1, 0x5613),
                        (10, 0x2ffd), (10, 0x310b), (10, 0x2477), (10, 0x25b3),
                        (10, 0x2b2f), (10, 0x2e81), (10, 0x32db), (10, 0x32ff),
                        (10, 0x3485), (10, 0x3675), (13, 0x0003), (13, 0x00ed), (13, 0x01b9), (13, 0x025b),
                        (0, 16+0xb02-0x22), (0, 16+0xb0a-0x22), (10, 0x0c97), (10, 0x1395),
                        (10, 0x1945), (10, 0x1997), (10, 0x1a39), (10, 0x12ef),
                        (8, 0x068b), (8, 0x09e1), (8, 0x0ae1), (8, 0x0d33),
                        (15, 0x0003), (15, 0x0089), (15, 0x014d), (15, 0x04cd),
                        (15, 0x0785), (15, 0x0d53), (15, 0x0e71), (15, 0x12e5),
                        (3, 0x13af), (3, 0x1475), (0, 16+0xb62-0x22), (0, 16+0xb7a-0x22),
                        (1, 0x0023), (1, 0x0cd7), (1, 0x0d0b), (0, 16+0xea-0x22),
                        (0, 16+0xba2-0x22), (0, 16+0xb8a-0x22), (15, 0x1563),
                        (15, 0x15b3), (15, 0x1703), (15, 0x1b1b), (15, 0x1cf7),
                        (15, 0x2669), (15, 0x2a3f), (15, 0x2fc7), (15, 0x300b),
                        (12, 0x0001), (20, 0x0003), (12, 0x032f), (20, 0x0e4f),
                        (0, 16+0xd12-0x22), (20, 0x0109), (20, 0x0643),
                        (12, 0x0237), (12, 0x02b5), (15, 0x1a25), (15, 0x178b),
                        (1, 0x2043), (1, 0x48af), (1, 0x48d3), (1, 0x491b),
                        (1, 0x49ad), (1, 0x4a69), (4, 0x3265), (4, 0x347f), (4, 0x3dc3), (4, 0x3f5d),
                        (0, 16+0x622-0x22), (20, 0x0a3b), (20, 0x0acf),
                        (20, 0x0d77), (4, 0x31b3), (4, 0x3761), (4, 0x35b9), (4, 0x3d6d),
                        (4, 0x3ef7), (4, 0x3f59), (0, 16+0x62a-0x22),
                        (0, 16+0x652-0x22), (4, 0x1f61), (4, 0x23c5), (4, 0x1fa9), (4, 0x2293),
                        (7, 0x0043), (7, 0x0055), (0, 16+0x7da-0x22),
                        (4, 0x3a35), (4, 0x3b95), (7, 0x1855), (0, 16+0x80a-0x22), (7, 0x191f),
                        (1, 0x338f), (1, 0x37dd), (1, 0x3445), (1, 0x34ef),
                        (1, 0x35b9), (1, 0x385f), (7, 0x18cd), (7, 0x216d), (7, 0x1cab), (7, 0x196f),
                        (7, 0x1ee3), (7, 0x2307), (10, 0x41e7), (4, 0x293b), (4, 0x2fe1), (10, 0x2963),
                        (0, 16+0x512-0x22), (4, 0x24ed), (10, 0x3e5f), (10, 0x4225),
                        (19, 0x0151), (19, 0x0179), (0, 16+0xcba-0x22),
                        (0, 16+0xce2-0x22), (3, 0x0bfb), (1, 0x5615), (10, 0x181f), (19, 0x0b21), (19, 0x06bb),
                        (1, 0x1913), (1, 0x5233), (1, 0x3023), (0, 16+0x50a-0x22),
                        (4, 0x0bfb), (3, 0x0ca1), (1, 0x2099), (17, 0x0b1d),
                        (17, 0x0bed), (1, 0x17c9), (0, 16+0xbfa-0x22),
                        (3, 0x1531), (3, 0x1563), (17, 0x0015), (1, 0x1fe9), (17, 0x0dbd),
                        (17, 0x1237), (17, 0x125f), (17, 0x1373),
                        (3, 0x14af), (3, 0x14f1), (17, 0x265f), (17, 0x2685), (17, 0x103a),
                        (19, 0x0377), (19, 0x153f), (19, 0x11fb), (17, 0x4681), (17, 0x3c5d),
                        (6, 0x0bbc), (2, 0x0afc + operand), (1, 0x0b38), (1, 0x056e),
                        (14, 0x2ae1), (18, 0x175e), (1, 0x0922), (0, 16+0x6d2-0x22),
                        (1, 0x484c), (1, 0x5200), (1, 0x5216), (1, 0x5626),
                        (1, 0x4724), (1, 0x474a), (1, 0x476e), (1, 0x2302),
                        (17, 0x24b6), (17, 0x24ba), (3, 0x0c88), (3, 0x0c94),
                        (23, 0x0a5c), (23, 0x0aa4), (23, 0x0b34)):
        key = 'CODE', number
        name, data = resources[key]
        try:
            compare(obj, {**resources, key: (name, damaged(data, pos))}, rows)
        except ValueError:
            continue
        raise ValueError(f'Accepted changed CD code at {number}:{pos:04x}')
    key = 'HVof', 129
    name, path = resources[key]
    try:
        compare(obj, {**resources, key: (name, path[:-2])}, rows)
    except ValueError:
        pass
    else:
        raise ValueError('Accepted a shortened map path')
    key = 'DITL', 9020
    name, form = resources[key]
    try:
        compare(obj, {**resources, key: (name, damaged(form, 30+4*14))}, rows)
    except ValueError:
        pass
    else:
        raise ValueError('Accepted a changed fifth name field')
    for key in (('DITL', 2001), ('TEXT', 200), ('styl', 200), ('STR#', 2112), ('STR#', 2113),
                ('DITL', 9000), ('DITL', 9010), ('MENU', 1003), ('DITL', 2050), ('DITL', 9030), ('Scpt', 5310),
                ('DITL', 9200), ('DITL', 9201), ('DITL', 9202),
                ('STR#', 3021), ('STR#', 3026),
                ('DITL', 9090), ('DITL', 9100), ('DITL', 9130), ('DITL', 9150),
                ('STR#', 3000), ('STR#', 3004), ('STR#', 3005),
                ('STR#', 3007), ('STR#', 3014)):
        label, data = resources[key]
        pos = 31 if key in (('DITL', 9000), ('DITL', 9010)) else min(25, len(data)-1)
        try:
            compare(obj, {**resources, key: (label, damaged(data, pos))}, rows)
        except ValueError:
            pass
        else:
            raise ValueError(f'Accepted changed menu, dialog or script resource {key}')
    print('589 object and CD corruption checks passed.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--kit', type=Path, help='Build in an offline, disposable WSL guest')
    mode.add_argument('--object', type=Path, help='Static comparison without running a compiler')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/mpw')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    source = verify((ROOT/'src/otmac/helpers.c').read_bytes().replace(b'\r\n', b'\n'), 'helpers.c')
    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong Mac application fork')
    resources = mac_resources(fork)
    rows, _ = inventory(resources)
    check_evidence(resources, rows)
    obj = build(args.kit, source, args.output_dir) if args.kit else args.object.read_bytes()
    raw, raw_size, resolved, size, local, cross, callbacks, data_refs = compare(obj, resources, rows)
    require(sha256(obj).hexdigest() == OBJECT, 'Changed MPW object or record layout')
    if args.self_test:
        self_test(obj, resources, rows)
        if args.kit:
            check_decimals(args.kit)
    print(f'{raw} relocation-free functions match {raw_size} CD bytes directly.')
    print(f'{resolved} functions match {size} CD bytes at original addresses with '
          f'{local} local calls, {cross} cross-segment calls, {callbacks} callback addresses '
          f'and {data_refs} A5 data references.')
    print('362 A5 globals and the QuickDraw port and patterns checked, including 1511 initialized bytes.')
    print(f'{raw+resolved} complete MPW C functions cover {raw_size+size} Mac CD bytes.')


if __name__ == '__main__':
    main()
