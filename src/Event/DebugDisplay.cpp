#include "Event/DebugDisplay.h"

#include <stdio.h>

#include "Config.h"
#include "Event/Action.h"
#include "Event/Actor.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "MapTask.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "atn/StringUtil.h"
#include "db/MotionTable.h"

using namespace Event;

static const Column sActionColumns[] = {
    {"Frame", 50.0f}, {"Length", 60.0f}, {"FadeIn", 50.0f}, {"FadeOut", 60.0f}, {"Path", 220.0f}, {"Name", 100.0f},
};
static const Column sMotionColumns[] = {
    {"Frame", 70.0f}, {"Actor", 60.0f}, {"Motion", 180.0f}, {"Speed", 50.0f}, {"St.Frame", 80.0f}, {"Loop", 100.0f},
};
static const Column sCharaMotionColumns[] = {
    {"Actor", 80.0f}, {"Low", 70.0f},  {"Speed", 50.0f}, {"Frame", 40.0f}, {"Upper", 70.0f},
    {"Speed", 50.0f}, {"Frame", 40.0f}, {"Face", 70.0f},  {"Speed", 50.0f}, {"Frame", 40.0f},
};

void Table::Init(const Column* columns, int columnNum, int maxLineNum) {
    mColumns = columns;
    mColumnNum = columnNum;
    mLines.clear();
    // BUG: this should be maxLineNum.
    mLines.reserve(columnNum);
    mMaxLineNum = maxLineNum;
}

int Table::Add(const Line& line) {
    if (mColumnNum != line.mCells.size()) {
        return 0;
    }
    if (IsFull()) {
        mLines.back() = line;
    } else {
        mLines.push_back(line);
    }
    for (int i = mLines.size() - 1; i > 0; i--) {
        Line previous = mLines[i - 1];
        mLines[i - 1] = mLines[i];
        mLines[i] = previous;
    }
    return 1;
}

int Table::Replace(const Line& line) {
    if (mColumnNum != line.mCells.size()) {
        return 0;
    }
    for (int i = 0; i < (int)mLines.size(); i++) {
        if (line.mId == mLines[i].mId) {
            mLines[i] = line;
            return 1;
        }
    }
    return 0;
}

void Table::Draw(int row, float x, float y, float size) const {
    int firstRow = row;
    float offset = 0.0f;
    for (int i = 0; i < mColumnNum; i++) {
        std::string name = mColumns[i].mName;
        row = firstRow;
        atn::DrawHelper::GetInstance()->DrawFont(offset + (x + size), y + size * row++, -1000000.0f, size, size,
                                                 name.c_str(), 0xFF00EAAF, true);
        row++;
        for (int j = 0; j < (int)mLines.size(); j++) {
            std::string cell = mLines[j].mCells[i];
            atn::DrawHelper::GetInstance()->DrawFont(offset + (x + size), y + size * row++, -1000000.0f, size, size,
                                                     cell.c_str(), mLines[j].mColor, true);
        }
        offset += mColumns[i].mWidth;
    }
}

bool Table::Contains(uintptr_t id) const {
    for (int i = 0; i < (int)mLines.size(); i++) {
        if (id == mLines[i].mId) {
            return true;
        }
    }
    return false;
}

// "Cut Number": how many cuts follow until this one, -1 if it does not follow. The name is descriptive.
int GetCutNumber(int id) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    int count = 0;
    if (id == sequence->mStartCut) {
        return 0;
    }
    Cut* cut = sequence->FindCut(sequence->mStartCut);
    if (cut == 0) {
        return -1;
    }
    int next = cut->GetNextCutId();
    while (next != -1) {
        count++;
        if (id == next) {
            return count;
        }
        cut = sequence->FindCut(next);
        next = cut->GetNextCutId();
    }
    return -1;
}

// Removed by the linker. Reconstructed from the empty string at 0x80742908 in front of the texts of DrawFrame, modelled
// on the function above and on the lines of DrawCuts; the name and body are not proven. It does not use Node::GetName,
// which would otherwise stand in front of the constructor instead of behind DrawFrame (0x80222A24).
const char* GetCutSkipName(int id) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    Cut* cut = sequence->FindCut(id);
    return cut != 0 ? cut->GetSkipName() : "";
}

DebugDisplay::DebugDisplay() : mPage(0), mX(30.0f), mY(30.0f), mSize(14.0f), mCutId(-1), mUnk74(0) {
    Init();
}

// Only inlined, the name is descriptive: the constructor of the game sets mCutId and mUnk74 twice, and the three
// calls of the tables with 25 rows stay calls while the constructors of the tables are inlined.
inline void DebugDisplay::Init() {
    mActions.Init(sActionColumns, 6, 25);
    mMotions.Init(sMotionColumns, 6, 25);
    mCharaMotions.Init(sCharaMotionColumns, 10, 25);
    mCutId = -1;
    mUnk74 = 0;
    mDraw[0] = DrawFrame;
    mDraw[1] = DrawSequence;
    mDraw[2] = DrawCuts;
    mDraw[3] = DrawActions;
    mDraw[4] = DrawMotions;
    mDraw[5] = DrawCharaMotions;
}

void DebugDisplay::Draw(int page) {
    if (page < 6 && mDraw[page] != 0) {
        if (mPage != page) {
            Config::instance_->mDrawSystemInfo = 0;
        }
        mPage = page;
        mDraw[mPage](this);
    }
}

static inline void DrawFrameText(const std::string& text, float x, float y) {
    atn::DrawHelper::GetInstance()->DrawFont(x, y, -1000000.0f, 12.0f, 12.0f, text.c_str(), 0xFFFFFFFF, false, 0, 0.0f,
                                             false);
}

static inline float GetTotalFrame(int id, float frame) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    float current = 0.0f;
    for (int i = 0; i < (int)sequence->mCuts.size(); i++) {
        Cut* other = sequence->GetCut(i);
        if (id == other->GetId()) {
            current += frame;
            break;
        }
        current += other->mLength;
    }
    return current;
}

static inline int GetLength() {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    int total = 0;
    for (int i = 0; i < (int)sequence->mCuts.size(); i++) {
        total += sequence->GetCut(i)->mLength;
    }
    return total;
}

void DebugDisplay::DrawFrame(DebugDisplay* info) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return;
    }
    const Cut* cut = sequence->GetCurrentCut();
    if (cut == 0) {
        return;
    }
    float frame = sequence->mFrame;
    float x = 40.0f;
    float y = 246.0f;
    std::string text = atn::Format("Event       : %s\n", sequence->GetName());
    DrawFrameText(text, x, y);
    y += 13.0f;
    text = atn::Format("Cut Number  : %d\n", GetCutNumber(cut->GetId()));
    DrawFrameText(text, x, y);
    y += 13.0f;
    text = atn::Format("Cut Name    : %s\n", cut->GetName());
    DrawFrameText(text, x, y);
    y += 13.0f;
    text = atn::Format("Cut Frame   : %.02f / %.02f\n", frame, (float)cut->mLength);
    DrawFrameText(text, x, y);
    y += 13.0f;

    text = atn::Format("Total Frame : %.02f / %.02f\n", GetTotalFrame(cut->GetId(), frame), (float)GetLength());
    DrawFrameText(text, x, y);
    y += 13.0f;

    int hasMultiAudio = Manager::s_Instance->mHasMultiAudio;
    text = "MA          : ";
    if (hasMultiAudio) {
        text += Manager::s_Instance->GetPlayingAudioName();
    } else {
        text += "\n";
    }
    DrawFrameText(text, x, y);
    y += 13.0f;
    text = "MA Delay    : ";
    if (hasMultiAudio) {
        text += atn::Format("%.02f\n", Manager::s_Instance->GetMultiAudioTime() - Manager::s_Instance->GetEventTime());
    }
    DrawFrameText(text, x, y);
    y += 13.0f;
    text = atn::Format("Fps         : %.02f\n", Manager::s_Instance->GetFps());
    DrawFrameText(text, x, y);
    Config::instance_->mDrawSystemInfo = 2;
}

void DebugDisplay::DrawSequence(DebugDisplay* info) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return;
    }
    char text[256];
    int row = 1;
    const char* cameraName = "error";
    switch (Manager::s_Instance->mActiveCamera) {
    case 0:
        cameraName = "main";
        break;
    case 1:
        cameraName = "sub1";
        break;
    case 2:
        cameraName = "sub2";
        break;
    case 3:
        cameraName = "sub3";
        break;
    }
    int memory = sequence->mMem / 1024;
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, "Event Info:", 0xFFFFFFFF, true);
    row++;
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, "Manager:", 0xFFFFFFFF, true);
    sprintf(text, " state=%s, cam=%s, mem=%d KB", Manager::s_Instance->IsSceneReady() ? "Ready" : "Initializing",
            cameraName, memory);
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    const char* skipping = Manager::s_Instance->IsSkipping() ? "1" : "0";
    sprintf(text, " speed=%.2f, skipping=%s ", Manager::s_Instance->mFrameStep, skipping);
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    sprintf(text, " curCamIndex=%d, preCamIndex=%d ", Manager::s_Instance->mActiveCamera,
            Manager::s_Instance->GetPreCamIndex());
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    sprintf(text, " charaNum=%d ", (int)Manager::s_Instance->mCharas.size());
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    row++;

    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, "Seqence:", 0xFFFFFFFF, true);
    sprintf(text, " state=%s, id=%d ", sequence->GetStateName(), sequence->GetId());
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    std::string type = sequence->GetTypeName();
    char mapName[256];
    MapTask::GetMapNameFromId(mapName, sequence->GetMapInfo().mType, sequence->GetMapInfo().mId,
                              sequence->GetMapInfo().mSub);
    int waitMode = sequence->mWaitMode;
    sprintf(text, " name=%s, type=%s, waitMode=%d, map=%s ", sequence->GetName(), type.c_str(), waitMode,
            mapName);
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    sprintf(text, " messageFile=%s ", sequence->mMessageFile.c_str());
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    const char* customFov = sequence->mFlag.mCustomFov ? "1" : "0";
    const char* emptyHands = sequence->mFlag.mEmptyHands ? "1" : "0";
    sprintf(text, " startCut=%d, emptyHands=%s, customFov=%s, ", sequence->mStartCut, emptyHands, customFov);
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    sprintf(text, " orientation=%f, cutNumber=%d ", atn::RadToDeg(sequence->mOrientation),
            (int)sequence->mCuts.size());
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    sprintf(text, " Origin: x=%f, y=%f, z=%f ", sequence->GetOrigin().x, sequence->GetOrigin().y,
            sequence->GetOrigin().z);
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    sprintf(text, " Pos   : x=%f, y=%f, z=%f ", sequence->GetPos().x, sequence->GetPos().y, sequence->GetPos().z);
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    sprintf(text, " Frame: cur=%.2f ", sequence->mFrame);
    // BUG: info->mX instead of info->mY; both are 30.
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mX + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
    int isPlaying0 = sequence->mEnvSounds[0].GetCore() != 0;
    int isPlaying1 = sequence->mEnvSounds[1].GetCore() != 0;
    int isPlaying2 = sequence->mEnvSounds[2].GetCore() != 0;
    int isPlaying3 = sequence->mEnvSounds[3].GetCore() != 0;
    sprintf(text, " sndChannel=[%s][%s][%s][%s]", isPlaying0 ? " " : "X", isPlaying1 ? " " : "X",
            isPlaying2 ? " " : "X", isPlaying3 ? " " : "X");
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
}

void DebugDisplay::DrawCuts(DebugDisplay* info) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return;
    }
    char text[256];
    int row = 1;
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, "Cut List:", 0xFFFFFFFF, true);
    row++;
    sprintf(text, "Cut: num=%d", (int)sequence->mCuts.size());
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize * row++, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);

    // Ten cuts at a time.
    int num = sequence->mCuts.size();
    int pageNum = num / 10 + 1;
    int first = 0;
    for (int i = 1; i < pageNum; i++) {
        if (i * 10 <= sequence->mCurrentCutIndex) {
            first = i * 10;
        }
    }
    int last = first + 10;
    if (last >= num) {
        last = num;
    }
    for (int i = first; i < last; i++) {
        if (i == sequence->mCurrentCutIndex) {
            sprintf(text, ">");
            // BUG: info->mX instead of info->mY; both are 30.
            atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mX + info->mSize * row, -1000000.0f, info->mSize,
                                             info->mSize, text, 0xFFFFFFFF, true);
        }
        Cut* cut = sequence->GetCut(i);
        if (i < 9) {
            const char* start = cut->mId == sequence->mStartCut ? "StartCut" : "";
            sprintf(text, "[%02d]: id=%d, name=%s,  next=%d, len=%d, skip=%s, %s", i, cut->GetId(), cut->GetName(),
                    cut->GetNextCutId(), cut->GetLength(), cut->GetSkipName(), start);
        } else {
            const char* start = cut->mId == sequence->mStartCut ? "StartCut" : "";
            sprintf(text, "[%02d]: id=%d, name=%s, next=%d, len=%d, skip=%s, %s", i, cut->GetId(), cut->GetName(),
                    cut->GetNextCutId(), cut->GetLength(), cut->GetSkipName(), start);
        }
        // BUG: info->mX instead of info->mY; both are 30.
        atn::DrawHelper::GetInstance()->DrawFont(info->mX + info->mSize, info->mX + info->mSize * row++, -1000000.0f,
                                                 info->mSize, info->mSize, text, 0xFFFFFFFF, true);
    }
}

bool DebugDisplay::IsNewAction(const Action* action, uintptr_t id, int list) const {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return false;
    }
    int start = action->GetStartFrame();
    int end = action->GetEndFrame();
    int length = end - start;
    if (start == 0 && length == 0) {
        end = 1;
    }
    float frame = sequence->mFrame;
    if (start <= frame && end >= frame) {
        switch (list) {
        case 0:
            if (mActions.Contains(id)) {
                return false;
            }
            return true;
        case 1:
            if (action->GetType() == ActionType::TYPE_ACTOR_MOTION ||
                action->GetType() == ActionType::TYPE_ACTOR_POSITION ||
                action->GetType() == ActionType::TYPE_ACTOR_FACIAL) {
                return true;
            }
            return false;
        }
    }
    return false;
}

void DebugDisplay::DrawActions(DebugDisplay* info) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return;
    }
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize, -1000000.0f, info->mSize, info->mSize,
                                             "Current Actions List:", 0xFFFFFFFF, true);
    const Cut* cut = sequence->GetCurrentCut();
    if (cut == 0) {
        return;
    }
    int cutId = cut->GetId();
    Line line;
    std::string cell;
    if (info->mCutId != cutId) {
        info->mCutId = cutId;
        char text[256];
        sprintf(text, "Next Cut [%s]\n", cut->GetName());
        cell = text;
        line.mCells.push_back(cell);
        cell = "";
        for (int i = 0; i < 5; i++) {
            line.mCells.push_back(cell);
        }
        line.mId = 0;
        line.mColor = 0xFFC0C0C0;
        info->mActions.Add(line);
    }
    for (int i = 0; i < cut->GetSectionCount(); i++) {
        Section* section = cut->GetSection(i);
        for (int j = 0; j < section->GetChannelCount(); j++) {
            Channel* channel = section->GetChannel(j);
            for (int k = 0; k < channel->GetActionCount(); k++) {
                const Action* action = channel->GetAction(k);
                if (info->IsNewAction(action, (uintptr_t)action, 0) &&
                    sequence->GetState() == Event::Sequence::STATE_PLAYING) {
                    char text[256];
                    line.mCells.clear();
                    sprintf(text, "%d", action->GetStartFrame());
                    line.mCells.push_back(text);
                    sprintf(text, "%d", action->GetEndFrame() - action->GetStartFrame());
                    line.mCells.push_back(text);
                    sprintf(text, "%d", action->GetFadeIn());
                    line.mCells.push_back(text);
                    sprintf(text, "%d", action->GetFadeOut());
                    line.mCells.push_back(text);
                    sprintf(text, "%s.%s", section->GetName(), channel->GetName());
                    line.mCells.push_back(text);
                    sprintf(text, "%s", action->GetName());
                    line.mCells.push_back(text);
                    line.mId = (uintptr_t)action;
                    info->mActions.Add(line);
                }
            }
        }
    }
    info->mActions.Draw(3, info->mX, info->mY, info->mSize);
}

void DebugDisplay::AddMotion(const Action* action, int motionNo, float speed, int startFrame, int isLoop, int isUpper) {
    uintptr_t id = (uintptr_t)action + isUpper;
    unsigned int color = 0xFFFFFFFF;
    if (1.0f != speed) {
        if (speed >= 0.8f && speed <= 1.2f) {
            color = 0xFFFFFF00;
        } else {
            color = 0xFFFF0000;
        }
    } else if (0.0f != startFrame) {
        color = 0xFFFF0000;
    }
    Line line;
    line.mCells.push_back(atn::Format("%d", action->GetStartFrame()));
    line.mCells.push_back(action->GetSection()->GetName());
    line.mCells.push_back(db::GetMotionNameFromMotionId(motionNo));
    line.mCells.push_back(atn::Format("%.2f", speed));
    line.mCells.push_back(atn::Format("%d", startFrame));
    line.mCells.push_back(isLoop ? "O" : "X");
    line.mId = id;
    line.mColor = color;
    if (mMotions.Contains(id)) {
        mMotions.Replace(line);
    } else {
        mMotions.Add(line);
    }
}

void DebugDisplay::DrawMotions(DebugDisplay* info) {
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return;
    }
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize, -1000000.0f, info->mSize, info->mSize,
                                             "Current Motions List:", 0xFFFFFFFF, true);
    const Cut* cut = sequence->GetCurrentCut();
    if (cut == 0) {
        return;
    }
    int cutId = cut->GetId();
    if (info->mCutId != cutId) {
        info->mCutId = cutId;
        Line line;
        line.mCells.push_back(atn::Format("Next Cut [%s]\n", cut->GetName()));
        for (int i = 0; i < 5; i++) {
            line.mCells.push_back("");
        }
        line.mId = 0;
        line.mColor = 0xFFC0C0C0;
        info->mMotions.Add(line);
    }
    for (int i = 0; i < cut->GetSectionCount(); i++) {
        Section* section = cut->GetSection(i);
        for (int j = 0; j < section->GetChannelCount(); j++) {
            Channel* channel = section->GetChannel(j);
            for (int k = 0; k < channel->GetActionCount(); k++) {
                const Action* action = channel->GetAction(k);
                if (!info->IsNewAction(action, 0, 1)) {
                    continue;
                }
                switch (action->GetType()) {
                case ActionType::TYPE_ACTOR_MOTION: {
                    int motionNo = action->FindParam("motion")->GetMotionNo();
                    float speed = action->FindParam("speed")->GetFloat();
                    int start = action->FindParam("start")->GetFrame();
                    int isLoop = action->FindParam("loop")->GetFlag();
                    info->AddMotion(action, motionNo, speed, start, isLoop, 0);
                    if (action->FindParam("part_mot")->GetFlag()) {
                        int upperNo = action->FindParam("up_mot")->GetMotionNo();
                        float upperSpeed = action->FindParam("up_speed")->GetFloat();
                        int upperStart = action->FindParam("up_start")->GetFrame();
                        int isUpperLoop = action->FindParam("up_loop")->GetFlag();
                        info->AddMotion(action, upperNo, upperSpeed, upperStart, isUpperLoop, 1);
                    }
                    break;
                }
                case ActionType::TYPE_ACTOR_POSITION: {
                    const Param* param = action->FindParam("sync_use");
                    if (param != 0 && param->GetFlag()) {
                        int actorId = section->GetId();
                        const Actor* actor = sequence->GetActors().Find(actorId);
                        const atn::Model* model = actor != 0 ? actor->GetModel() : 0;
                        int motionNo = action->FindParam("sync_mot")->GetMotionNo();
                        info->AddMotion(action, motionNo, model != 0 ? model->GetMotionSpeed(0) : 0.0f, 0, 1, 0);
                    }
                    break;
                }
                case ActionType::TYPE_ACTOR_FACIAL: {
                    int motionNo = action->FindParam("motion")->GetMotionNo();
                    float speed = action->FindParam("speed")->GetFloat();
                    int start = action->FindParam("start")->GetFrame();
                    int isLoop = action->FindParam("loop")->GetFlag();
                    info->AddMotion(action, motionNo, speed, start, isLoop, 0);
                    break;
                }
                }
            }
        }
    }
    info->mMotions.Draw(3, info->mX, info->mY, info->mSize);
}

void DebugDisplay::DrawCharaMotions(DebugDisplay* info) {
    static const int sMotionSets[] = {0, 3, 4};  // lower half, upper half and face
    const Sequence* sequence = Manager::GetInstance()->GetCurrentSequence();
    if (sequence == 0) {
        return;
    }
    atn::DrawHelper::GetInstance()->DrawFont(info->mX, info->mY + info->mSize, -1000000.0f, info->mSize, info->mSize,
                                             "Character motions List:", 0xFFFFFFFF, true);
    const Cut* cut = sequence->GetCurrentCut();
    if (cut == 0) {
        return;
    }
    info->mCharaMotions.Clear();
    for (int i = 0; i < cut->GetSectionCount(); i++) {
        Section* section = cut->GetSection(i);
        if (section->GetType() != ActionType::CATEGORY_ACTOR) {
            continue;
        }
        int actorId = section->GetId();
        const Actor* actor = sequence->GetActors().Find(actorId);
        if (actor == 0) {
            continue;
        }
        const atn::Model* model = actor->GetModel();
        if (model == 0) {
            continue;
        }
        Line line;
        line.mCells.push_back(section->GetName());
        for (int j = 0; j < 3; j++) {
            int motionNo = model->GetMotionNo(sMotionSets[j]);
            float speed = model->GetMotionSpeed(sMotionSets[j]);
            float frame = model->GetMotionFrame(sMotionSets[j]);
            line.mCells.push_back(motionNo < 0 ? "" : db::GetMotionNameFromMotionId(motionNo));
            line.mCells.push_back(motionNo < 0 ? std::string("") : atn::Format("%.2f", speed));
            line.mCells.push_back(motionNo < 0 ? std::string("") : atn::Format("%.0f", frame));
        }
        info->mCharaMotions.Add(line);
    }
    info->mCharaMotions.Draw(3, info->mX, info->mY, info->mSize);
}
