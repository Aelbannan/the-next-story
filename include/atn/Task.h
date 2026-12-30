#ifndef ATN_TASK_H
#define ATN_TASK_H

#include "atn/TaskBase.h"

namespace atn {

// Verified sizeof(atn::Task) == 0x48 from __ct__Q23atn4TaskFPQ23atn4Task (0x800D1D3C)
// and Init (0x800D1D94). Derived task fields begin at +0x48.
// Confirmed RSO methods (docs/lastworld_tools_symbols.txt):
//   Task(Task* parent), ~Task(), Query(), Execute(), LoopExecute(), Draw(), DeleteCallBack(Task*),
//   DeleteTask(), FreezeTask(), MeltTask(), IsFreezeTask() const, IsQueriedTask() const,
//   IsChildTaskAllQueried(), SetTaskPause(int)
// Member names without a source in their comment are descriptive.
class Task : public TaskBase {
public:
    // Bits of mFlags. Names descriptive, from the functions below and from Task.cpp.
    enum {
        TASK_FLAG_PAUSE = 1,           // SetTaskPause
        TASK_FLAG_QUERIED = 2,         // Query has returned true
        TASK_FLAG_FREEZE = 4,          // FreezeTask
        TASK_FLAG_ROOT = 0x10,         // LoopExecute and the others work on it although it may have a parent
        TASK_FLAG_EXECUTED = 0x20,     // Execute has run once, Draw needs it
        // Not in the game, for a split screen (CoopPlayers): whose picture has the task and everything below it. What
        // only the second player sees is not drawn with the others, but by CoopPlayers::DrawSecond.
        TASK_FLAG_VIEW_FIRST = 0x100,
        TASK_FLAG_VIEW_SECOND = 0x200,
        TASK_FLAG_VIEWS = TASK_FLAG_VIEW_FIRST | TASK_FLAG_VIEW_SECOND,
        TASK_FLAG_DELETE = 0xDEAD0000  // DeleteTask, all of these bits
    };
    explicit Task(Task* parent);
    virtual ~Task();
    virtual bool Query() { return true; }  // 0x800D2860
    virtual void Execute() {}  // 0x8004312C
    virtual void Draw() {}      // 0x80043128
    virtual void DeleteCallBack(Task* task) {}  // 0x80013CAC

    void DeleteTask();
    void FreezeTask() { mFlags |= 4; }  // out of line at 0x80244CAC
    void MeltTask() { mFlags &= ~4; }
    bool IsFreezeTask() const { return (mFlags & 4) == 4; }
    // The name is descriptive, from SetTaskPause. CharaTask::IsRunning only gets the registers of
    // Em314Ivy::SetActionMode, 0x80311BB8 and 0x803123D0 when it tests both flags through functions.
    bool IsPausedTask() const { return (mFlags & 1) == 1; }
    bool IsQueriedTask() const { return (mFlags & 2) == 2; }
    // The two bits that Draw() needs. Inlined in ResetShutdown::Update; the name is descriptive.
    void SetDrawnTask() { mFlags |= 0x22; }
    void SetViews(unsigned int flags) { mFlags = (mFlags & ~TASK_FLAG_VIEWS) | flags; }  // TASK_FLAG_VIEW_
    void DrawTree();  // not in the game: Draw() for this task and the ones below
    // Inlined in BattleTask::Explode; the name is descriptive.
    bool IsDeleteRequestedTask() const { return (mFlags & 0xDEAD0000) == 0xDEAD0000; }
    bool IsChildTaskAllQueried();
    void SetTaskPause(int pause);

    // 0x800D2494, name in LastWorld_tools.rso: runs Query() and Execute() of all tasks below the root
    void LoopExecute();
    void DrawRoot();            // 0x800D2AD8, name descriptive: runs Draw() of all tasks below the root
    void DestroyDeletedRoot();  // 0x800D2D7C, name descriptive: destroys the tasks that got DeleteTask() below the root
    // 0x800D3F28, name descriptive: this gets DeleteCallBack(task); with 0 this forgets its own receiver
    void SetDeleteCallBack(Task* task);
    void FreezeChildTasks();    // 0x800D4558, name descriptive: FreezeTask() for all tasks below this one
    void MeltChildTasks();      // 0x800D4DB8, name descriptive: MeltTask() for all tasks below this one
    unsigned int GetFlags() const { return mFlags; }
    Task* GetRoot() const { return mRoot; }  // inlined in D2A_TaskInstanceBase<32, 8>::SetTask, name descriptive
    Task* GetFirstChild() const { return mFirstChild; }
    Task* GetNextSibling() const { return mNextSibling; }  // inlined in MapPartsGimmickLoc::SetScene, name descriptive
    Task* GetParent() const { return mParent; }  // inlined in gmk::RotaryRoom::ListUnits, name descriptive

protected:
    // 0x800D1DDC and 0x800D2248, both inlined; the names are descriptive.
    void AddChild(Task* child) {
        if (child != 0) {
            child->mParent = this;
            Task** link = &mFirstChild;
            if (mFirstChild != 0) {
                do {
                    link = &(*link)->mNextSibling;
                } while (*link != 0);
            }
            *link = child;
        }
    }
    void RemoveChild(Task* child) {
        Task** link = &mFirstChild;
        if (child != 0) {
            if (*link == 0) {
                return;
            }
            while (child != *link) {
                link = &(*link)->mNextSibling;
                if (*link == 0) {
                    return;
                }
            }
            *link = (*link)->mNextSibling;
            child->mParent = 0;
        } else {
            *link = 0;
        }
    }

    void Init(Task* parent);         // 0x800D1D94, name descriptive: initialization
    void Destroy();                  // 0x800D2398, name descriptive: runs the delete callback and destroys this task
    void QueryChildren();            // 0x800D26A4, name descriptive: Query() for the tasks below a paused task
    void ExecuteChildren();          // 0x800D2868, name descriptive: Query() and Execute() for the tasks below
    void DrawChildren();             // 0x800D2C50, name descriptive: Draw() for the tasks below
    void DestroyDeletedChildren();   // 0x800D32B8, name descriptive: destroys the tasks below that got DeleteTask()
    void DestroyChildren();          // 0x800D37B8, name descriptive: destroys all tasks below
    // 0x800D3B74, name descriptive: destroys this task, the next ones and all below them
    void DestroySiblings();
    // 0x800D4280, name descriptive: are this task, the next ones and all below them queried
    bool IsQueriedAll();
    void FreezeSiblingTasks();       // 0x800D498C, name descriptive: FreezeTask() for the same tasks
    void MeltSiblingTasks();         // 0x800D51EC, name descriptive: MeltTask() for the same tasks

    Task* mFirstChild;   // +0x18
    Task* mNextSibling;  // +0x1C
    Task* mParent;       // +0x20
    Task* mRoot;         // +0x24
    Task* mDeleteCallBackTask;           // +0x28, gets DeleteCallBack(this) when this task is destroyed (Task::Destroy)
    // +0x2C is alignment padding; nothing writes it.
    unsigned long long mDeleteCallBackId;  // +0x30, mId of that task; the call is skipped if it changed
    unsigned int mFlags;                 // +0x38 (root init = 0x52; high half 0xDEAD = delete requested)
    unsigned int mChildCount;            // +0x3C: of a root all tasks of its tree, itself too
    int mDeleteDelay;                    // +0x40, set to 1 by a delete request (Task::DeleteTask), destroyed at 0
    void (*mDeleteFunc)(Task* task);     // +0x44, called instead of the virtual destructor when set (Task::Destroy)
};

} // namespace atn

#endif // ATN_TASK_H
