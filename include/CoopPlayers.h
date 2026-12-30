#pragma once
#ifndef COOPPLAYERS_H
#define COOPPLAYERS_H

// Not in the game: the setting "coop", two players in the story on a split screen (tns/coop.hpp).
//
// The game has one player: the first character of PlayerManager, whom the camera, the buttons and the displays belong
// to. The second player has an ally, also as CharaTask::TYPE_PLAYER, and a camera, a CharaPadData, a GameUI, a
// CrossbowMenuTask and the reticle of their own. `Scope` exchanges all of that with what the game has, for as long as
// something runs that is the second player's: their character, their camera and what only their picture shows.
//
// The screen is only split while the game is played. For everything else, `Leave` gives the ally back to the computer
// and the lead back to the character of the story, so that events and menus find the party as they know it.

class CharaTask;
class CrossbowMenuTask;
class GameUI;
class PlayerTask;

class CoopPlayers {
public:
    enum { PLAYER_FIRST = 0, PLAYER_SECOND = 1, PLAYER_NUM = 2 };

    // Main loop, in this order: before the pads are read, before the tasks run, before they are drawn and after that.
    static void EnableController();
    static void Update();
    static void CheckBeforeDraw();
    static void DrawSecond();

    // From GameTask::Execute, behind the camera of the first player.
    static void UpdateSecond();

    // One player from now on, until the next Update finds the game played again. Called before anything that is about
    // the party of the story. Does nothing for a single player.
    static void Leave();
    // The character is deleted.
    static void Forget(const PlayerTask* player);
    static void Forget(const GameUI* ui);
    static void Forget(const CrossbowMenuTask* menu);

    static bool IsActive() { return sIsActive; }
    static bool IsSecondTurn() { return sIsSecondTurn; }
    // Whom the player controls, 0 for the second one without a split screen
    static PlayerTask* GetPlayer(int player);
    // Of the player who controls the character, else those of the first one
    static GameUI* GetUI(const CharaTask* chara);
    static CrossbowMenuTask* GetCrossbowMenu(const CharaTask* chara);
    // For messages that both players get: the displays of the second one if `ui` are those of the first one, else 0
    static GameUI* GetOtherUI(const GameUI* ui);
    // With those of the first one. They are loaded when the screen is split.
    static void ReleaseBattleLayouts();
    // From CharaTask::DrawRegister: the texts over the head have another place in the picture of the second player.
    static void AddOverheadTexts(CharaTask* chara);
    static void ShakeSecond(int frame, float x, float y);

    // Makes the game that of the second player.
    class Scope {
    public:
        explicit Scope(bool isSecond) : mIsEntered(isSecond && sIsActive && !sIsSecondTurn) {
            if (mIsEntered) {
                Enter();
            }
        }
        ~Scope() {
            if (mIsEntered && sIsSecondTurn) {  // Leave may have ended it
                Exit();
            }
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        bool mIsEntered;
    };

    // Around the update of a character: its action must not be ended meanwhile.
    class Execution {
    public:
        explicit Execution(const PlayerTask* player) : mLast(sExecuting) { sExecuting = player; }
        ~Execution() { sExecuting = mLast; }
        Execution(const Execution&) = delete;
        Execution& operator=(const Execution&) = delete;

    private:
        const PlayerTask* mLast;
    };

private:
    static void Enter();  // of Scope
    static void Exit();

    static bool IsPlayed();
    static bool CanPlay(PlayerTask* player);
    static bool PrepareSecondUI();
    static void Start();
    static void ShowSplit(bool isShown);
    static void TakeSecond(PlayerTask* player);
    static void ReleaseSecond();
    static void SetFirst(PlayerTask* player);
    static PlayerTask* FindNext(PlayerTask* current, PlayerTask* other);
    static void UpdateMembers();
    static void UpdateLeash();
    static void ControlSelection(int player);
    static void ShowSelectedSkill(int player);

    static bool sIsActive;
    static bool sIsSecondTurn;
    static const PlayerTask* sExecuting;
};

#endif  // COOPPLAYERS_H
