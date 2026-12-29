#ifndef GIMMICKCOMMON_H
#define GIMMICKCOMMON_H

#include "GimmickMotionCommand.h"
#include "GimmickStateCommand.h"
#include "MotionId.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Model.h"
#include "atn/MatrixUtil.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "gmk/ScriptParam.h"

namespace atn {
class ColliBase;
class CsvTab;
class Scene;
class Texture;
struct LocatorNode;
}  // namespace atn

namespace db {
struct Skill;
}  // namespace db

namespace gs {
struct GimmickPoint;
}  // namespace gs

// Argument of Damaged, cleared and given a damage value by gmk::LandMine (0x80421048). sizeof 0x30.
// The names are descriptive.
struct GimmickDamageParam {
    int mDamage;              // +0x00, amount: gmk::FragileObject subtracts it (0x803F3F38)
    int mUnk04[3];            // +0x04, never used
    atn::Vector3 mPosition;   // +0x10, position of the hit (BattleTask::Explode)
    atn::Vector3 mDirection;  // +0x1C, direction used by gmk::Brazier (0x80407C68)
    CharaTask* mAttacker;     // +0x28, read by gmk::FragileObject (0x803F3F0C)
    const db::Skill* mSkill;  // +0x2C (BattleTask::Explode)
};

// Base of every gimmick (the gmk:: classes). Data ends at +0xF4; vtable 0x8078C9D8 with 27 slots.
//
// SetTask, Update, ScriptTrigger, GetCurrentModel and Start are RSO names with matching signatures. That Start is
// slot 8 is inferred: GimmickManager::Start calls it on every gimmick. The names of the other slots are descriptive;
// slot 24 has no name because its overrides do not agree. The slots with a body here are weak in the game: they sit
// after the last function of GimmickCommon.cpp or in the first file that needs them.
// Start in slot 8 follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
// The members are public because Item, GimmickManager and the game scenes access them directly.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
// The names of the members are descriptive, unless a comment says something else.
class GimmickCommon : public atn::Task {
public:
    // Values of mLoadState. Names descriptive, from CheckCommonState.
    enum { LOAD_STATE_REQUEST = 0, LOAD_STATE_FILE = 1, LOAD_STATE_RESOURCES = 2, LOAD_STATE_DONE = 3 };
    // Values of mKind, the thousands of the gimmick id. The names are those of the classes that SetTask creates.
    enum {
        KIND_FRAGILE_OBJECT = 1, KIND_AUTOMATIC_DOOR = 2, KIND_PLAY_EFFECT = 4, KIND_ON_OFF = 5,
        KIND_REINFORCE_POINT = 6, KIND_CANNONBALL = 7, KIND_ITEM = 8, KIND_MEETING_SPOT = 9, KIND_SWING_OBJECT = 10,
        KIND_LEAF = 11, KIND_BAT = 13, KIND_PIGEON_MANAGER = 14, KIND_PIGEON_MANAGER_2 = 15, KIND_BRAZIER = 16,
        KIND_CANNON = 17, KIND_DROP_ITEM = 18, KIND_SWING_OBJECT_2 = 19, KIND_CHICKEN_MANAGER = 20,
        KIND_TREASURE_BOX = 21, KIND_HEAL_POINT = 22, KIND_FALLING_TOWER = 24, KIND_TRAP = 26, KIND_COFFIN = 27,
        KIND_MOTION_OBJECT = 28, KIND_SKELTONS_MIRROR = 29, KIND_LEMON = 30, KIND_BANANA = 31, KIND_FLAMING_ARROW = 32,
        KIND_OCEAN = 33, KIND_WAIT_OBJECT = 34, KIND_BULLET_POINT = 35, KIND_COURTYARD = 36, KIND_FIREWORKS = 37,
        KIND_ARENA_FLOOR = 38, KIND_AUGUR = 39, KIND_ROOM_LIGHT = 40, KIND_LAND_MINE = 41, KIND_SHAKE_CAMERA = 42,
        KIND_ATTRACT_HATE_POINT = 43, KIND_CHARA_LIGHT = 44, KIND_DOOR_SEAL = 45, KIND_ROTARY_ROOM = 46,
        KIND_SPARK_CUBE = 48, KIND_FLY_OBJ_MANAGER = 49, KIND_INTERACTION_SPOT = 50, KIND_MAP_LIFT = 51,
        KIND_RAIN_DROPS = 52, KIND_OPEN_BOARD = 53, KIND_FLOATING_BOX = 54, KIND_CHARA_OBJ = 55, KIND_PASS_BOARD = 56,
        KIND_WATER_LEVEL = 57, KIND_TODOME_COUNT_UP = 58, KIND_LEMON_BUCKET = 59, KIND_RANDOM_MERCHANT = 60,
        KIND_RANDOM_ITEM = 61, KIND_SAVE_POINT = 63, KIND_WINDY_ITEM = 64, KIND_LOTTA_SUMMON = 65, KIND_CHAIN = 66,
        KIND_CHARA_PATH_MOVE = 67
    };
    GimmickCommon(atn::Task* parent, int id, int no);  // 0x803EC568

    virtual ~GimmickCommon();                                   // slot 0  0x803EC69C
    virtual bool Query() { return true; }                       // slot 1  0x803EDF74
    virtual void Execute() {}                                   // slot 2  0x803EDF70
    virtual void Draw() {}                                      // slot 3  0x803EDF6C
    virtual bool IsLoadingResource();                           // slot 5  0x803ECB7C, are the resources loading
    virtual void ParseFile();                                   // slot 6  0x803ECBCC, parse the gimmick's CSV file
    virtual void ParseFileAfterLoad();                          // slot 7  0x803ECBD0
    virtual void Start() { ClearCommands(); }                   // slot 8  0x803EDF5C
    virtual void ClearCommands();                               // slot 9  0x803ECB84
    virtual void Pause() {                                      // slot 10 0x803EDF40
        mWasFrozen = IsFreezeTask();
        FreezeTask();
    }
    virtual void Resume() {                                     // slot 11 0x803EDF24
        if (mWasFrozen == 0) {
            MeltTask();
        }
    }
    virtual atn::Model* GetCurrentModel() { return 0; }         // slot 12 0x80012A14
    virtual void SetScene(atn::Scene* scene) {}                 // slot 13 0x803EDF20
    virtual int ScriptTrigger(gmk::ScriptParam* param) { return 0; }  // slot 14 0x80012714
    virtual int Damaged(GimmickDamageParam* param) { return 0; }  // slot 15 0x800FA4F4
    // slot 16 0x803EDE34
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);
    virtual void Operate(CharaTask* chara);                     // slot 17 0x803EDF1C
    virtual const atn::ColliBase* GetDamageColli() const { return 0; }  // slot 18 0x802AEABC
    virtual atn::Vector3 GetCenterPosition() const { return mPosition; }  // slot 19 0x800EB488
    virtual float GetRadius() const { return 0.0f; }            // slot 20 0x800FA4EC
    virtual int IsDamageable() const { return 0; }              // slot 21 0x80017944
    virtual bool IsActive() { return false; }                   // slot 22 0x801B7794
    virtual int GetInfo(int kind) { return 0; }                 // slot 23 0x803A04B8
    virtual void Slot24(int arg0, int arg1) {}                  // slot 24 0x800E2FDC
    virtual void SetMindows(atn::MindowsFolder* parent);       // slot 25 0x803ED92C, add debug-menu entries
    virtual void SetGimmickState(int state);                    // slot 26 0x803EDAF0, set the state directly

    static GimmickCommon* SetTask(atn::Task* parent, int id, int no);  // 0x803EC16C, creates the gimmick class for id
    static GimmickCommon* SetTask(atn::Task* parent, const gs::GimmickPoint* point);      // the same for a scene point

    void SetPosition(const atn::Vector3& position) { mPosition = position; }  // 0x80498EAC
    // Weak functions in the game, the names are descriptive.
    void SetRotation(const atn::Vector3& rotation) { mRotation = rotation; }  // 0x80498EC0
    void SetScale(const atn::Vector3& scale) { mScale = scale; }              // 0x80498ED4
    void SetLocData(int state) { mLocData = state; }                            // 0x80498EE8
    void SetReflect(int value) { mReflect = value; }                            // 0x80498EF0
    // Weak functions in the game, the names are descriptive.
    int GetId() const { return mId; }                              // 0x804635A4
    int GetNo() const { return mNo; }                              // 0x804635AC
    int GetKind() const { return mKind; }                          // 0x80279798
    const atn::Vector3& GetPosition() const { return mPosition; }  // 0x802797A0
    const atn::Vector3& GetRotation() const { return mRotation; }  // name descriptive
    // Inlined in 0x800112E0 like CharaTask::GetDirection, the name is descriptive.
    atn::Vector3 GetDirection() const {
        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
        direction.Transform(atn::RotMatrixY(mRotation.y));
        return direction;
    }
    GimmickCommon* GetNext() const { return mNext; }               // 0x802797D4
    int GetState() const { return mState; }      // 0x8013A184, weak function in the game
    int GetVisible() const { return mVisible; }  // 0x8013A18C, weak function in the game
    int CheckCommonState();                               // 0x803EC91C, loads and parses the CSV file; 0 once done
    void MakeNameKey(char* buf);                          // 0x803EC758
    void Update(atn::Model& model, int calcMatrix);       // 0x803ED0D4, writes the gimmick transform to the model
    void UpdateModelBase(atn::ModelBase& model, int calcMatrix);  // the same for a model without motions
    // 0x803EC7A0, name descriptive: reads the model attribute columns
    void ReadModelAttributes(atn::ModelBase* model, atn::CsvTab* csv);
    // 0x803ED5D0, name descriptive: advances the motion and its motion commands
    void UpdateMotion(atn::Model* model);
    void DrawModelBase(atn::ModelBase* model);            // the same for a model without motions
    void DrawModel(atn::Model* model);                    // 0x803ED774, name descriptive: draws the model if visible
    void AppendToList(GimmickCommon* gimmick);            // appends gimmick to the list that starts here
    void RemoveFromList(GimmickCommon* gimmick);          // unlinks gimmick from the list that starts here
    void SetLightMap(atn::Texture* lightMap, const atn::LocatorNode* locator);  // 0x803EDB0C
    void ApplyLightMap(atn::ModelBase* model);  // 0x803EDB18, name descriptive
    void DrawName();                                      // prints the debug name at the gimmick position

    int mId;                          // +0x48
    int mNo;                          // +0x4C
    int mKind;                        // +0x50, mId / 1000
    int mState;                       // +0x54, debug label "state"
    int mLocData;                     // +0x58, initial state chosen by the scene
    GimmickCommon* mNext;             // +0x5C, list of GimmickManager
    atn::LH_Binary mFile;             // +0x60, "gm%03d_%03d" CSV file
    int mLoadState;                   // +0x68, LOAD_STATE_ value (GimmickCommon::CheckCommonState)
    atn::Vector3 mPosition;           // +0x6C
    atn::Vector3 mRotation;           // +0x78, radians
    atn::Vector3 mRotOffset;          // +0x84, second rotation, applied before mRotation (0x803ECE18)
    atn::Vector3 mScale;              // +0x90
    int mVisible;                     // +0x9C
    int mWasFrozen;                   // +0xA0, was the task already frozen when Pause ran
    int mReflect;                     // +0xA4, set by a column of the model line (0x803EC7EC)
    atn::Texture* mLightMap;          // +0xA8, set by GimmickCommon::SetLightMap
    const atn::LocatorNode* mLocator;  // +0xAC, set by GimmickCommon::SetLightMap
    GimmickMotionCommand mMotionCommand;  // +0xB0
    GimmickStateCommand* mStateCommand;   // +0xE4
    int mHelpAction;                  // +0xE8, -1
    int mHelpGimmickAction;           // +0xEC, -1
    atn::MindowsScopePtr mFolder;     // +0xF0, debug-menu folder
};

#endif  // GIMMICKCOMMON_H
