#include "CoopPlayers.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "BattleTask.h"
#include "Config.h"
#include "CrossbowMenuTask.h"
#include "Event/Manager.h"
#include "GameEventScript.h"
#include "GameMessageWindow.h"
#include "GameTask.h"
#include "GameUI.h"
#include "HomeButtonMenu.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "PopupTask.h"
#include "TeamAIManager.h"
#include "atn/FadeCapture.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/VideoTHP.h"
#include "atn/WiiPad.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "tns/config.hpp"
#include "tns/coop.hpp"
#include "tns/sys/host_alloc.hpp"

bool CoopPlayers::sIsActive = false;
bool CoopPlayers::sIsSecondTurn = false;
const PlayerTask* CoopPlayers::sExecuting = 0;

namespace {

const int NO_CHARA = -1;
const int RETURN_DELAY = 15;       // updates that the game is played before the screen is split again
const int SKILL_INFO_TIME = 60;    // updates that the name of a selected skill is shown
const float JOIN_DISTANCE = 500.0f;  // from the other player to an ally whom somebody can take

PlayerTask* sFirst = 0;
PlayerTask* sSecond = 0;
PlayerTask* sStoryLeader = 0;  // who leads the party without this mode
bool sIsShown = false;         // is the screen split; not below the HOME menu
int sDelay = 0;
// Characters (chara ids) that the players had when the screen was last split
int sChoices[CoopPlayers::PLAYER_NUM] = {NO_CHARA, NO_CHARA};
int sSkillInfoTimes[CoopPlayers::PLAYER_NUM] = {0, 0};
tns::coop::Leash sLeash;

// What Scope exchanges
GameUI* sUI = 0;
CrossbowMenuTask* sCrossbowMenu = 0;
bool sIsUIReady = false;
CharaPadData sKeyInput;
BattleTask::Reticle sReticle;
atn::RenderConfig::Dof sFirstDof;
PlayerTask* sPrevious = 0;  // in front of sSecond in the list of PlayerManager

// There since the first split, as a copy of GameTask::mCamera
std::optional<GameCamera>& GetSecondCamera() {
    static tns::NeverDestroyed<std::optional<GameCamera>> sCamera;
    return sCamera.get();
}

// Who has asked for the texts over their head in this frame
tns::HostVector<CharaTask*>& GetOverheadCharas() {
    static tns::NeverDestroyed<tns::HostVector<CharaTask*>> sCharas;
    return sCharas.get();
}

// The shape of the picture has changed: once more with the projection for it.
void RefreshCamera() {
    atn::RenderManager* render = atn::RenderManager::instance_;
    atn::Camera camera = render->GetCamera();
    camera.CalcMatrix();
    render->SetCamera(camera);
}

int GetCharaId(const PlayerTask* player) {
    return player != 0 ? player->GetCharaId() : NO_CHARA;
}

}  // namespace

// Is the game in a state in which both players can move? For everything else there is one picture.
bool CoopPlayers::IsPlayed() {
    GameTask* game = GameTask::Order();
    if (tns::config::getCoop() == tns::config::Coop::Off || MP::Manager2::instance_ != 0 || game == 0 ||
        !game->IsQueriedTask() || game->IsDeleteRequestedTask() || game->GetNextSceneInfo().HasStep()) {
        return false;
    }
    GameScene* scene = game->GetCurrentScene();
    Event::Manager* events = Event::Manager::s_Instance;
    if (scene == 0 || !scene->IsQueriedTask() || scene->GetEventScript() == 0 || events == 0 || gVideoTHP != 0 ||
        game->GetState() != GameTask::STATE_PLAY || events->GetCurrentSequence() != 0 || events->IsBlackMaskShown()) {
        return false;
    }
    if (game->mTutorialPopup != 0 || game->mTutorialTask != 0 || game->mGameOverRequest != 0 ||
        game->mOpenMenuRequest != 0 || game->mActionCameraRequest != 0 || game->mActionCameraChara != 0 ||
        game->mActionCamera.mIsRunning != 0 || !game->IsFadeFinished() || game->mFadeCapture->mActive != 0) {
        return false;
    }
    const int mode = game->GetCamera().GetMode();
    if (mode == GameCamera::MODE_BIRD_VIEW || mode == GameCamera::MODE_CONTROL) {
        return false;
    }
    const GameMessageWindow* window = GameUI::instance_ != 0 ? GameUI::instance_->GetMessageWindow() : 0;
    if (GameUI::instance_ == 0 || CrossbowMenuTask::instance_ == 0 || (window != 0 && window->GetState() != 0)) {
        return false;
    }
    PlayerTask* leader = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetLeader() : 0;
    return leader != 0 && leader->IsQueriedTask() && !leader->GetControlLock() && atn::WiiPad::instance_ != 0 &&
           atn::WiiPad::instance_->IsConnected(atn::WiiPad::CHANNEL_1);
}

// Can somebody take the character?
bool CoopPlayers::CanPlay(PlayerTask* player) {
    return player != 0 && player->IsMainChara() && player->IsQueriedTask() && !player->IsDeleteRequestedTask() &&
           player->IsLiving() && !player->IsUntargetable() && !player->GetControlLock() && player->IsVisible();
}

PlayerTask* CoopPlayers::GetPlayer(int player) {
    if (player == PLAYER_SECOND) {
        return sIsActive ? sSecond : 0;
    }
    if (sIsActive) {
        return sFirst;
    }
    return PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetLeader() : 0;
}

GameUI* CoopPlayers::GetUI(const CharaTask* chara) {
    return sIsActive && !sIsSecondTurn && chara == sSecond ? sUI : GameUI::instance_;
}

CrossbowMenuTask* CoopPlayers::GetCrossbowMenu(const CharaTask* chara) {
    return sIsActive && !sIsSecondTurn && chara == sSecond ? sCrossbowMenu : CrossbowMenuTask::instance_;
}

GameUI* CoopPlayers::GetOtherUI(const GameUI* ui) {
    return sIsActive && ui != sUI ? sUI : 0;
}

void CoopPlayers::ShakeSecond(int frame, float x, float y) {
    if (sIsActive && !sIsSecondTurn) {
        GetSecondCamera()->mShake.Start(frame, x, y);
    }
}

void CoopPlayers::Enter() {
    sIsSecondTurn = true;
    GameTask* game = GameTask::instance_;
    std::swap(game->mCamera, *GetSecondCamera());
    std::swap(Config::instance_->GetKeyInput(), sKeyInput);
    BattleTask::instance_->SwapReticle(sReticle);
    sFirstDof = atn::RenderConfig::instance_->GetDof();
    atn::RenderManager::instance_->SwapCameras();
    std::swap(GameUI::instance_, sUI);
    std::swap(CrossbowMenuTask::instance_, sCrossbowMenu);
    atn::Pad::sPlayerPort = atn::Pad::PORT_1;
    sPrevious = PlayerManager::instance_->MoveToFront(sSecond);
}

void CoopPlayers::Exit() {
    PlayerManager::instance_->MoveBehind(sSecond, sPrevious);
    sPrevious = 0;
    atn::Pad::sPlayerPort = atn::Pad::PORT_0;
    std::swap(CrossbowMenuTask::instance_, sCrossbowMenu);
    std::swap(GameUI::instance_, sUI);
    atn::RenderManager::instance_->SwapCameras();
    atn::RenderConfig::instance_->SetDof(sFirstDof);
    BattleTask::instance_->SwapReticle(sReticle);
    std::swap(Config::instance_->GetKeyInput(), sKeyInput);
    std::swap(GameTask::instance_->mCamera, *GetSecondCamera());
    sIsSecondTurn = false;
}

void CoopPlayers::ReleaseBattleLayouts() {
    if (sUI != 0 && !sIsActive) {
        sUI->ReleaseBattleLayouts();
    }
}

// The displays of the second player. They are made when they are needed for the first time, and stay with the GameTask.
bool CoopPlayers::PrepareSecondUI() {
    GameTask* game = GameTask::instance_;
    if (sUI == 0) {
        sUI = new (MEMORY_TAG_1, "", "", 0) GameUI(game);
        sUI->SetViews(atn::Task::TASK_FLAG_VIEW_SECOND);
        sUI->LoadCommonLayouts();
        sIsUIReady = false;
    }
    if (GameUI::instance_->HasBattleLayouts() && !sUI->HasBattleLayouts()) {
        sUI->LoadBattleLayouts();
        sIsUIReady = false;
    }
    if (sCrossbowMenu == 0) {
        sCrossbowMenu = new (MEMORY_TAG_1, "", "", 0) CrossbowMenuTask(game);
        sCrossbowMenu->SetViews(atn::Task::TASK_FLAG_VIEW_SECOND);
    }
    if (!sIsUIReady) {
        // Frozen tasks are not loaded either
        sUI->MeltTask();
        sCrossbowMenu->MeltTask();
        if (!sUI->IsQueriedTask() || sUI->IsLoadingLayouts() || !sCrossbowMenu->IsQueriedTask()) {
            return false;
        }
        sUI->StopCommonLayouts();
        sUI->StopBattleLayouts();
        sUI->FreezeTask();
        sCrossbowMenu->FreezeTask();
        sIsUIReady = true;
    }
    return true;
}

// The next one of the party. The order is that of the player types: the list changes with each leader.
PlayerTask* CoopPlayers::FindNext(PlayerTask* current, PlayerTask* other) {
    PlayerTask* members[db::PLAYER_TYPE_JACKAL + 1] = {};
    const int count = sizeof(members) / sizeof(members[0]);
    int currentNo = -1;
    int otherNo = -1;
    for (PlayerTask* player = PlayerManager::instance_->GetLeader(); player != 0; player = player->GetNext()) {
        const int type = db::GetPlayerTypeFromCharaId(player->GetCharaId());
        if (type < 0 || type >= count) {
            continue;
        }
        members[type] = player;
        currentNo = player == current ? type : currentNo;
        otherNo = player == other ? type : otherNo;
    }
    const PlayerTask* center = other != 0 ? other : current;
    const int no = tns::coop::findNextMember(count, currentNo, otherNo, [&](int index) {
        PlayerTask* player = members[index];
        return CanPlay(player) && (center == 0 || (player->GetPosition() - center->GetPosition()).GetSquareLength() <
                                                      JOIN_DISTANCE * JOIN_DISTANCE);
    });
    return no >= 0 ? members[no] : 0;
}

void CoopPlayers::SetFirst(PlayerTask* player) {
    PlayerTask* last = PlayerManager::instance_->GetLeader();
    if (player != last) {
        last->SetSkillPackNo(0);
        if (last != sExecuting && last->IsLiving()) {
            last->ResetControl(0, 0, 0);
        }
        last->SetCrouch(0);
        last->SetPlayerTarget(0, 1);
        // The leader has the script id and the place in the teams that belong to the character of the story, who has
        // those of the leader. Nobody else may have others than their own, or Leave could not give them back.
        const int scriptId = last->GetScriptId();
        PlayerManager::instance_->SetLeader(player, 1);
        player->SetScriptId(scriptId);  // Zael gets none from SetLeader
        if (sStoryLeader != 0 && last != sStoryLeader && player != sStoryLeader) {
            PlayerManager::instance_->SwapScriptIds(last, sStoryLeader);
        }
        GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
        if (GameUI::instance_ != 0) {
            GameUI::instance_->ClearPlayerInfo();
        }
    }
    sFirst = player;
}

void CoopPlayers::TakeSecond(PlayerTask* player) {
    sSecond = player;
    player->StopPointMove();
    player->SetType(CharaTask::TYPE_PLAYER);
    player->ResetControl(0, 0, 0);
    sLeash.reset();
    Scope scope(true);
    GameTask::instance_->GetCamera().RestoreMode();
    GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
    GameTask::instance_->GetCamera().Update();
    GameUI::instance_->ClearPlayerInfo();
}

// The computer plays the ally again.
void CoopPlayers::ReleaseSecond() {
    PlayerTask* player = sSecond;
    sSecond = 0;
    if (player == 0) {
        return;
    }
    player->SetSkillPackNo(0);
    player->SetPlayerTarget(0, 1);
    player->SetType(CharaTask::TYPE_FRIEND);
    if (player != sExecuting && player->IsLiving()) {
        player->ResetControl(0, 0, 0);
    }
    player->SetCrouch(0);
    player->SetGuard(0);
}

void CoopPlayers::ShowSplit(bool isShown) {
    if (sIsShown == isShown) {
        return;
    }
    sIsShown = isShown;
    atn::RenderManager* render = atn::RenderManager::instance_;
    if (isShown) {
        tns::config::setSplit(tns::config::getCoop());
        atn::Camera other = render->GetOtherCamera();
        other.CalcMatrix();
        render->StartSplit(other);
    } else {
        tns::config::setSplit(tns::config::Coop::Off);
        render->EndSplit();
    }
    RefreshCamera();
}

void CoopPlayers::Start() {
    PlayerManager* players = PlayerManager::instance_;
    PlayerTask* leader = players->GetLeader();
    if (!CanPlay(leader) || FindNext(0, leader) == 0 || !PrepareSecondUI()) {
        return;
    }
    // Whoever they had before; the second player goes first, or the first one takes their character
    PlayerTask* first = leader;
    PlayerTask* second = 0;
    for (PlayerTask* player = leader; player != 0; player = player->GetNext()) {
        const bool isNear = (player->GetPosition() - leader->GetPosition()).GetSquareLength() <
                            JOIN_DISTANCE * JOIN_DISTANCE;
        if (!isNear || !CanPlay(player)) {
            continue;
        }
        if (GetCharaId(player) == sChoices[PLAYER_FIRST]) {
            first = player;
        } else if (GetCharaId(player) == sChoices[PLAYER_SECOND]) {
            second = player;
        }
    }
    if (second == first || second == 0) {
        second = FindNext(0, first);
    }
    if (second == 0) {
        return;
    }

    sStoryLeader = leader;
    SetFirst(first);
    GameTask* game = GameTask::instance_;
    atn::RenderManager* render = atn::RenderManager::instance_;
    // Boxes and scripts choose a camera for where the first player is
    GameCamera& camera = GetSecondCamera().emplace(game->mCamera);
    camera.mMapMode = GameCamera::MODE_DEFAULT;
    camera.mMapParamChange.End();
    camera.mActionParamChange.End();
    camera.mCameraBox = 0;
    camera.mIsBoxDof = 0;
    camera.mTarget = 0;
    camera.mTurnChara = 0;
    camera.StopEffects();
    sKeyInput = CharaPadData();
    sReticle = BattleTask::Reticle();
    render->SetOtherCamera(render->GetCamera());
    sUI->ClearAll();
    sUI->ClearCurrentAccessPoint();
    sUI->MeltTask();
    sIsActive = true;
    ShowSplit(true);
    TakeSecond(second);
    {
        // It still has the allies of the last time, and they may be gone
        Scope scope(true);
        GameUI::instance_->ResetFriends();
    }
    sSkillInfoTimes[PLAYER_FIRST] = sSkillInfoTimes[PLAYER_SECOND] = 0;
}

void CoopPlayers::Leave() {
    if (!sIsActive) {
        return;
    }
    if (sIsSecondTurn) {
        Exit();
    }
    // Somebody else leads the party in other parts of the story
    sChoices[PLAYER_FIRST] = sFirst != sStoryLeader ? GetCharaId(sFirst) : NO_CHARA;
    sChoices[PLAYER_SECOND] = GetCharaId(sSecond);
    ReleaseSecond();
    sIsActive = false;
    sDelay = RETURN_DELAY;
    PlayerManager* players = PlayerManager::instance_;
    if (players != 0 && players->GetLeader() == sFirst && sFirst != 0 && sStoryLeader != 0) {
        SetFirst(sStoryLeader);
        sStoryLeader->SetSkillPackNo(0);
    }
    sFirst = 0;
    sStoryLeader = 0;
    if (sUI != 0) {
        sUI->StopCommonLayouts();
        sUI->StopBattleLayouts();
        sUI->FreezeTask();
    }
    if (sCrossbowMenu != 0) {
        sCrossbowMenu->FreezeTask();
    }
    ShowSplit(false);
}

void CoopPlayers::Forget(const PlayerTask* player) {
    if (!sIsActive || (player != sFirst && player != sSecond && player != sStoryLeader)) {
        return;
    }
    if (sIsSecondTurn) {
        Exit();  // while the list of PlayerManager still has everybody
    }
    const PlayerTask* second = sSecond;
    PlayerManager* players = PlayerManager::instance_;
    GameTask* game = GameTask::instance_;
    if (player == sFirst && sStoryLeader != 0 && player != sStoryLeader && players != 0 &&
        players->GetLeader() == player && game != 0 && game->GetCurrentScene() != 0 && TeamAIManager::instance_ != 0) {
        // Leave would find no first player whose lead it could give back
        ReleaseSecond();
        const int scriptId = player->GetScriptId();
        players->SetLeader(sStoryLeader, 1);
        sStoryLeader->SetScriptId(scriptId);
        sStoryLeader->SetSkillPackNo(0);
        game->GetCamera().StartRollBack(1, 1, -1.0f);
        if (GameUI::instance_ != 0) {
            GameUI::instance_->ClearPlayerInfo();
        }
    }
    // Leave must not touch it any more
    if (player == sSecond) {
        sSecond = 0;
    }
    if (player == sStoryLeader) {
        sStoryLeader = 0;
    }
    if (player == sFirst) {
        sFirst = 0;
    }
    Leave();
    if (player == second) {
        sChoices[PLAYER_SECOND] = NO_CHARA;
    }
}

void CoopPlayers::Forget(const GameUI* ui) {
    if (sIsSecondTurn) {
        Exit();
    }
    if (GameUI::instance_ == ui) {
        GameUI::instance_ = 0;
    }
    if (ui == sUI) {
        sUI = 0;
        sIsUIReady = false;
    }
    Leave();  // each player needs one
}

void CoopPlayers::Forget(const CrossbowMenuTask* menu) {
    if (sIsSecondTurn) {
        Exit();
    }
    if (CrossbowMenuTask::instance_ == menu) {
        CrossbowMenuTask::instance_ = 0;
    }
    if (menu == sCrossbowMenu) {
        sCrossbowMenu = 0;
        sIsUIReady = false;
    }
    Leave();
}

// Deaths and other losses. Only the character of the story has the lives of the party: if it dies, the first player gets
// it back, and the game goes on or is over as for one player.
void CoopPlayers::UpdateMembers() {
    if (PlayerManager::instance_->GetLeader() != sFirst) {
        Leave();  // a script has chosen another one
        return;
    }
    if (sFirst != sStoryLeader && !sStoryLeader->IsLiving()) {
        if (sSecond == sStoryLeader) {
            ReleaseSecond();
        }
        SetFirst(sStoryLeader);
    } else if (sFirst != sStoryLeader && !CanPlay(sFirst)) {
        PlayerTask* next = FindNext(sFirst, sSecond);
        if (next == sFirst) {
            ReleaseSecond();  // the first player goes on with the last one
            next = sStoryLeader;
        }
        SetFirst(next);
    }
    if (sSecond == 0 || !CanPlay(sSecond)) {
        PlayerTask* next = FindNext(sSecond, sFirst);
        const bool isAlone = next == 0 || next == sSecond;
        ReleaseSecond();
        if (isAlone) {
            Leave();
            return;
        }
        TakeSecond(next);
    }
    // Scripts give a character back to the computer when they are done with it
    if (sSecond->GetCtrlMode() == CharaTask::CONTROL_MODE_AI) {
        sSecond->SetControlMode(CharaTask::CONTROL_MODE_PLAYER);
    }
}

void CoopPlayers::UpdateLeash() {
    if (!sLeash.update((sSecond->GetPosition() - sFirst->GetPosition()).GetLength())) {
        return;
    }
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    atn::Vector3 position = sFirst->GetPosition();
    const int no = scene->FindMovePoint(position, 0x80000000, 0, 0, -1.0f, 1);
    if (no != 0) {
        const atn::Vector3 point = scene->GetMovePointByNo(no)->mPosition;
        if ((point - position).GetSquareLength() < 150.0f * 150.0f) {
            position = point;
        }
    }
    sSecond->SetPosition(position);
    sSecond->SetRotation(sFirst->GetRotation());
    sSecond->ResetControl(0, 0, 0);
    Scope scope(true);
    GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
}

// Right of the cross: another character. Left: another skill for the magic, unless it is for the bolts of a crossbow.
void CoopPlayers::ControlSelection(int no) {
    PlayerTask* player = no == PLAYER_FIRST ? sFirst : sSecond;
    PlayerTask* other = no == PLAYER_FIRST ? sSecond : sFirst;
    const atn::Pad::Port port = no == PLAYER_FIRST ? atn::Pad::PORT_0 : atn::Pad::PORT_1;
    if (atn::Pad::instance_->Press(port, atn::Pad::KEY_RIGHT)) {
        PlayerTask* next = FindNext(player, other);
        if (next == player || next == 0) {
            return;
        }
        if (no == PLAYER_FIRST) {
            SetFirst(next);
        } else {
            ReleaseSecond();
            TakeSecond(next);
        }
        sSkillInfoTimes[no] = 0;
        atn::SE::Play("SE_UICOM_001", 1.0f, 0, -1);
        return;
    }
    const atn::static_vector<SkillPack, 4>& packs = player->GetStatus()->GetSkillPacks();
    int packNo = player->GetSkillPackNo();
    const int packNum = packs.size();
    if (packNo >= packNum) {
        packNo = 0;
    }
    // Up and Down choose the bolt then, and Left the first one
    const CrossbowMenuTask* menu = no == PLAYER_FIRST ? CrossbowMenuTask::instance_ : sCrossbowMenu;
    const bool hasBolts = player->HasCrossbow() || (menu != 0 && !menu->IsFreezeTask());
    if (!hasBolts && atn::Pad::instance_->Press(port, atn::Pad::KEY_LEFT) && packNum > 0) {
        const int lastNo = packNo;
        for (int i = 1; i <= packNum; i++) {
            const int next = (packNo + i) % packNum;
            if (packs[next].mSkillIds[0] > 0) {
                packNo = next;
                break;
            }
        }
        sSkillInfoTimes[no] = packs[packNo].mSkillIds[0] > 0 ? SKILL_INFO_TIME : 0;
        if (packNo != lastNo) {
            atn::SE::Play("SE_UICOM_001", 1.0f, 0, -1);
        }
    }
    player->SetSkillPackNo(packNo);
}

void CoopPlayers::ShowSelectedSkill(int no) {
    if (sSkillInfoTimes[no] <= 0) {
        return;
    }
    sSkillInfoTimes[no]--;
    PlayerTask* player = no == PLAYER_FIRST ? sFirst : sSecond;
    const atn::static_vector<SkillPack, 4>& packs = player->GetStatus()->GetSkillPacks();
    if (player->GetSkillPackNo() < (int)packs.size()) {
        const db::Skill* skill = db::GetSkill(packs[player->GetSkillPackNo()].mSkillIds[0]);
        (no == PLAYER_FIRST ? GameUI::instance_ : sUI)->ShowSkillInfo(skill, skill);
    }
}

// The game disconnects a controller that is not enabled as soon as it finds one.
void CoopPlayers::EnableController() {
    if (atn::WiiPad::instance_ != 0) {
        atn::WiiPad::instance_->mChannelEnabled[atn::WiiPad::CHANNEL_1] =
            tns::config::getCoop() != tns::config::Coop::Off;
    }
}

void CoopPlayers::Update() {
    if (!IsPlayed()) {
        Leave();
        sDelay = RETURN_DELAY;
        return;
    }
    if (HomeButtonMenu::instance_->IsOpen()) {
        if (sIsActive) {
            ShowSplit(false);
        }
        return;
    }
    if (!sIsActive) {
        if (sDelay > 0) {
            sDelay--;
            return;
        }
        Start();
        return;
    }
    if (sIsShown && tns::config::getSplit() != tns::config::getCoop()) {
        ShowSplit(false);  // the other layout
    }
    ShowSplit(true);
    UpdateMembers();
    if (!sIsActive) {
        return;
    }
    ControlSelection(PLAYER_FIRST);
    ControlSelection(PLAYER_SECOND);
    ShowSelectedSkill(PLAYER_FIRST);
    ShowSelectedSkill(PLAYER_SECOND);
    UpdateLeash();
}

void CoopPlayers::CheckBeforeDraw() {
    GetOverheadCharas().clear();
    if (sIsActive && (!IsPlayed() || sSecond == 0 || sSecond->IsDeleteRequestedTask() ||
                      sFirst->IsDeleteRequestedTask() || sStoryLeader->IsDeleteRequestedTask())) {
        Leave();
    }
}

void CoopPlayers::UpdateSecond() {
    if (!sIsActive || sSecond == 0) {
        return;
    }
    Scope scope(true);
    GameTask* game = GameTask::instance_;
    PlayerTask* player = sSecond;
    player->UpdateAimTarget();
    GameUI::instance_->UpdateButtonHelp();
    game->mCamera.CheckModeChange(player);
    if ((player->HasMainArms() || player->GetCtrlMode() != CharaTask::CONTROL_MODE_LOCK) && player->IsRunning()) {
        Execution execution(player);
        player->ControlButtons(game);
    }
    if (sIsSecondTurn && game->mUpdateCamera != 0) {
        game->mCamera.Update();
    }
}

void CoopPlayers::AddOverheadTexts(CharaTask* chara) {
    if (sIsActive && sIsShown) {
        GetOverheadCharas().push_back(chara);
    }
}

void CoopPlayers::DrawSecond() {
    if (!sIsActive || !sIsShown) {
        return;
    }
    atn::RenderManager* render = atn::RenderManager::instance_;
    Scope scope(true);
    render->mOwnViews = atn::RenderManager::VIEW_SECOND;
    for (CharaTask* chara : GetOverheadCharas()) {
        chara->DrawOverheadTextsAgain();
    }
    GameTask::instance_->DrawPlayerUI();
    if (!BattleTask::instance_->IsFreezeTask()) {
        BattleTask::instance_->DrawReticleLayouts();
    }
    GameUI::instance_->DrawTree();
    CrossbowMenuTask::instance_->DrawTree();
    if (PopupTask::instance_ != 0 && !BattleTask::instance_->IsFreezeTask()) {
        PopupTask::instance_->DrawTree();
    }
    render->mOwnViews = atn::RenderManager::VIEW_NONE;
}
