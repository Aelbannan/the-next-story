// Reads the binary file of an Event::Sequence: chunks of an identifier, a size and the data. The file name is
// descriptive.
#include "atn/File.h"

#include "Event/ActionCamera.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "MemoryTag.h"
#include "MotionId.h"
#include "atn/Crc.h"
#include "atn/Vector2.h"
#include "db/MapTable.h"
#include "tns/endian.hpp"

#include <string.h>

// The nodes of a reader. Its own type: the null check of its destructor skips only the loop, not the delete of the
// reader (0x8057D8C4). The name is descriptive.
struct NodeList {
    NodeList() : mUnk00(0) {}
    ~NodeList() {
        for (int i = 0; i < (int)mNodes.size(); i++) {
            delete mNodes[i];
        }
    }

    int mUnk00;                        // +0x00
    std::vector<Event::Node*> mNodes;  // +0x04: always empty; only the virtual destructor of the elements is known
};

// The objects that the chunks being read belong to, sizeof 0x5C (0x8057D8C4). The name is descriptive.
struct SequenceReader {
    SequenceReader()
        : mSequence(0), mCut(0), mLabel(0), mSection(0), mChannel(0), mAction(0), mParam(0), mMotion(0),
          mAnimation(0), mEffect(0), mModel(0), mDummy(0), mString(0), mCamera(0), mPose(0), mMovie(0), mPath(0),
          mActor(0), mCurve(0) {}

    NodeList mNodes;                         // +0x00
    Event::Sequence* mSequence;              // +0x10
    Event::Cut* mCut;                        // +0x14
    Event::Label* mLabel;                    // +0x18
    Event::Section* mSection;                // +0x1C
    Event::Channel* mChannel;                // +0x20
    Event::Action* mAction;                  // +0x24
    Event::Param* mParam;                    // +0x28
    Event::MotionData* mMotion;              // +0x2C
    Event::AnimationData* mAnimation;        // +0x30
    Event::EffectData* mEffect;              // +0x34
    Event::ModelData* mModel;                // +0x38
    Event::DummyData* mDummy;                // +0x3C
    Event::StringData* mString;              // +0x40
    Event::CameraData* mCamera;              // +0x44
    Event::PoseData* mPose;                  // +0x48
    Event::MovieData* mMovie;                // +0x4C
    Event::Path* mPath;                      // +0x50
    Event::Actor* mActor;                    // +0x54
    atn::BezierCubicCurve* mCurve;           // +0x58
};

// Reads the data of a chunk and returns how many bytes it used. The names of these functions are descriptive.
typedef int (*ChunkFunction)(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);

struct ChunkEntry {
    unsigned int mId;
    ChunkFunction mFunction;
};

struct ChunkHeader {
    tns::BE<unsigned int> mId;
    tns::BE<int> mSize;
};

static int ReadGroup(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCategory(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadSequence(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadSequenceName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadMessageFile(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadTownBlock(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadMotionId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadMotionName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadAnimationId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadAnimationName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadEffectId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadEffectName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadModelId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadModelName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int fn_80578E1C(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadDummyId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadDummyName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCameraId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCameraName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadPoseId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadPoseName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadMovieId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadMovieName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadPath(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadPathName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadPathPoint(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadActorId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadActorName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadStringId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadStringName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCurve(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCurvePoint(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCut(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCutFades(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadCutName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadLabel(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadLabelName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadSection(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadSectionName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadChannel(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadChannelName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadAction(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadActionName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadParam(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadMotionParam(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);
static int ReadForcePoint(unsigned int id, unsigned int size, const char* data, SequenceReader* reader);

static const ChunkEntry sChunkEntries[] = {
    {'CAT ', ReadCategory},
    {'SEQ2', ReadSequence},
    {'SENA', ReadSequenceName},
    {'SEMS', ReadMessageFile},
    {'ARGR', ReadGroup},
    {'ARNU', ReadTownBlock},
    {'MOGR', ReadGroup},
    {'MOID', ReadMotionId},
    {'MONA', ReadMotionName},
    {'ANGR', ReadGroup},
    {'ANID', ReadAnimationId},
    {'ANNA', ReadAnimationName},
    {'EFGR', ReadGroup},
    {'EFID', ReadEffectId},
    {'EFNA', ReadEffectName},
    {'MDGR', ReadGroup},
    {'MDID', ReadModelId},
    {'MDNA', ReadModelName},
    {'MDMA', fn_80578E1C},
    {'DUGR', ReadGroup},
    {'DUID', ReadDummyId},
    {'DUNA', ReadDummyName},
    {'CAGR', ReadGroup},
    {'CAID', ReadCameraId},
    {'CANA', ReadCameraName},
    {'POGR', ReadGroup},
    {'POID', ReadPoseId},
    {'PONA', ReadPoseName},
    {'MVGR', ReadGroup},
    {'MVID', ReadMovieId},
    {'MVNA', ReadMovieName},
    {'PAGR', ReadGroup},
    {'PATH', ReadPath},
    {'PANA', ReadPathName},
    {'POIN', ReadPathPoint},
    {'ACGR', ReadGroup},
    {'ACID', ReadActorId},
    {'ACNA', ReadActorName},
    {'STGR', ReadGroup},
    {'STID', ReadStringId},
    {'STNA', ReadStringName},
    {'CUT ', ReadCut},
    {'CUFA', ReadCutFades},
    {'CUNA', ReadCutName},
    {'LABE', ReadLabel},
    {'LANA', ReadLabelName},
    {'SECT', ReadSection},
    {'SCNA', ReadSectionName},
    {'CHAN', ReadChannel},
    {'CHNA', ReadChannelName},
    {'ACTI', ReadAction},
    {'ACT2', ReadAction},
    {'ATNA', ReadActionName},
    {'PARA', ReadParam},
    {'PAST', ReadMotionParam},
    {'FORC', ReadForcePoint},
    {'CVGR', ReadGroup},
    {'CURV', ReadCurve},
    {'CVPT', ReadCurvePoint},
};

static SequenceReader* s_Reader;

// The groups have no data of their own.
static int ReadGroup(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    return 0;
}

// Changes the actions of old files to the form that the game expects. The names of the two are descriptive.
static void ConvertOldAction(Event::Action* action) {
    if (action->GetType() == ActionType::TYPE_MESSAGE_PRINT) {
        float x = action->FindParam(CalcCrc32("pos_x", 0))->mValue.mFloat;
        float y = action->FindParam(CalcCrc32("offset", 0))->mValue.mFloat;
        if (0.0f != x || 0.0f != y) {
            float nearest = 999999.0f;
            int layout = 0;
            for (int i = 0; i < 3; i++) {
                float dx = x - gMessagePositions[i].x;
                float dy = y - gMessagePositions[i].y;
                float distance = dx * dx + dy * dy;
                if (distance < nearest) {
                    nearest = distance;
                    layout = i;
                }
            }
            Event::Param* param = action->FindParam(CalcCrc32("layout", 0));
            param->mType = Event::Param::TYPE_SELECTION;
            param->mValue.mInt = layout;
            param = action->FindParam(CalcCrc32("pos_x", 0));
            param->mType = Event::Param::TYPE_FLOAT;
            param->mValue.mFloat = 0.0f;
            param = action->FindParam(CalcCrc32("offset", 0));
            param->mType = Event::Param::TYPE_FLOAT;
            param->mValue.mFloat = 0.0f;
        }
    } else if (action->GetType() == ActionType::TYPE_ACTOR_MOTION) {
        if (action->GetFadeIn() != 0) {
            if (action->FindParam(CalcCrc32("transition", 0))->mValue.mInt == 0) {
                int fadeIn = action->GetFadeIn();
                Event::Param* param = action->FindParam(CalcCrc32("transition", 0));
                param->mType = Event::Param::TYPE_INT;
                param->mValue.mInt = fadeIn;
            }
            action->mFadeIn = 0;
        }
    } else if (action->GetType() == ActionType::TYPE_CAMERA_EFFECT) {
        if (action->GetParamInt(0) == Event::ActionCameraEffect::TYPE_CAPTURE_FADE && action->GetFadeIn() > 0) {
            action->mEndFrame = action->GetStartFrame() + action->GetFadeIn();
            action->mFadeIn = 0;
        }
    }
}

static void ConvertOldActions(Event::Sequence* sequence) {
    for (int i = 0; i < sequence->GetCutNum(); i++) {
        Event::Cut* cut = sequence->GetCut(i);
        for (int j = 0; j < cut->GetSectionCount(); j++) {
            Event::Section* section = cut->GetSection(j);
            for (int k = 0; k < section->GetChannelCount(); k++) {
                Event::Channel* channel = section->GetChannel(k);
                for (int l = 0; l < channel->GetActionCount(); l++) {
                    ConvertOldAction(channel->GetAction(l));
                }
            }
        }
    }
}

// CAT: the kind of the file. The text for another kind is not used.
static int ReadCategory(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    unsigned int category = tns::be_load<unsigned int>(data);
    if (category != 'EVEN') {
        char text[5];
        memcpy(text, data, 4);
        text[4] = 0;
    }
    return sizeof(category);
}

// SEQU, SEQ2: the sequence. The flags of the older form start four bits lower and overlap the wait mode. Only SEQ2
// is in sChunkEntries, so the older form is never read.
static int ReadSequence(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct SequenceChunk {
        tns::BE<unsigned int> mFlags;     // +0x00
        tns::BE<unsigned short> mMapId;   // +0x04
        unsigned char mMapType;  // +0x06
        unsigned char mMapSub;   // +0x07
        tns::BE<short> mStartCut;         // +0x08
        tns::BE<float> mOrigin[3];        // +0x0C
        tns::BE<float> mPos[3];           // +0x18
        tns::BE<float> mOrientation;      // +0x24
    };

    Event::Sequence* sequence = s_Reader->mSequence;
    s_Reader->mCut = 0;
    s_Reader->mLabel = 0;
    s_Reader->mSection = 0;
    s_Reader->mChannel = 0;
    s_Reader->mAction = 0;
    s_Reader->mParam = 0;
    if (id == 'SEQU') {
        SequenceChunk chunk;
        memcpy(&chunk, data, sizeof(chunk));
        sequence->mType = chunk.mFlags & 0xF;
        sequence->mWaitMode = chunk.mFlags >> 4 & 0xF;
        sequence->SetEmptyHands((chunk.mFlags & 0x20) != 0);
        sequence->SetBgm((chunk.mFlags & 0x40) != 0);
        sequence->SetCustomFov((chunk.mFlags & 0x80) != 0);
        sequence->SetCEvent((chunk.mFlags & 0x100) != 0);
        sequence->SetBackupLoc((chunk.mFlags & 0x200) != 0);
        sequence->mMapInfo = Event::Sequence::MapInfo(chunk.mMapId, chunk.mMapType, chunk.mMapSub);
        sequence->mStartCut = chunk.mStartCut;
        sequence->mOrigin = atn::Vector3(chunk.mOrigin[0], chunk.mOrigin[1], chunk.mOrigin[2]);
        sequence->mPos = atn::Vector3(chunk.mPos[0], chunk.mPos[1], chunk.mPos[2]);
        sequence->mOrientation = chunk.mOrientation;
        return sizeof(chunk);
    } else {
        SequenceChunk chunk;
        memcpy(&chunk, data, sizeof(chunk));
        sequence->mType = chunk.mFlags & 0xF;
        sequence->mWaitMode = chunk.mFlags >> 4 & 0xF;
        sequence->SetEmptyHands((chunk.mFlags & 0x100) != 0);
        sequence->SetBgm((chunk.mFlags & 0x200) != 0);
        sequence->SetCustomFov((chunk.mFlags & 0x400) != 0);
        sequence->SetCEvent((chunk.mFlags & 0x800) != 0);
        sequence->SetBackupLoc((chunk.mFlags & 0x1000) != 0);
        sequence->mMapInfo = Event::Sequence::MapInfo(chunk.mMapId, chunk.mMapType, chunk.mMapSub);
        sequence->mStartCut = chunk.mStartCut;
        sequence->mOrigin = atn::Vector3(chunk.mOrigin[0], chunk.mOrigin[1], chunk.mOrigin[2]);
        sequence->mPos = atn::Vector3(chunk.mPos[0], chunk.mPos[1], chunk.mPos[2]);
        sequence->mOrientation = chunk.mOrientation;
        return sizeof(chunk);
    }
}

// SENA: name of the sequence.
static int ReadSequenceName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mSequence->SetName(data);
    return size;
}

// SEMS: another name of the sequence, for mMessageFile.
static int ReadMessageFile(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mSequence->SetMessageFile(data);
    return size;
}

// ARNU: one of the numbers in mTownBlocks.
static int ReadTownBlock(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    struct NumberChunk {
        tns::BE<int> mNumber;  // +0x00
    };

    NumberChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    int number = chunk.mNumber;
    sequence->mTownBlocks.push_back(number);
    return sizeof(chunk);
}

// MOID: number of a motion.
static int ReadMotionId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    number += MOTION_ID::CH_EV01;
    s_Reader->mMotion = sequence->mMotions.Add("", number);
    return sizeof(number);
}

// MONA: name of the motion.
static int ReadMotionName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mMotion->SetName(data);
    return size;
}

// ANID: number of a 2D animation.
static int ReadAnimationId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    s_Reader->mAnimation = sequence->mAnimations.Add("", number);
    return sizeof(number);
}

// ANNA: name of the 2D animation.
static int ReadAnimationName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mAnimation->SetName(data);
    return size;
}

// EFID: number of an effect.
static int ReadEffectId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    s_Reader->mEffect = sequence->mEffects.Add("", number);
    return sizeof(number);
}

// EFNA: name of the effect.
static int ReadEffectName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mEffect->SetName(data);
    return size;
}

// MDID: number of a model.
static int ReadModelId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    s_Reader->mModel = sequence->mModels.Add("", number);
    return sizeof(number);
}

// MDNA: name of the model.
static int ReadModelName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mModel->SetName(data);
    return size;
}

// MDMA: second text of the model, is empty in every file of the game and is not read. So its meaning is unknown.
static int fn_80578E1C(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mModel->SetUnk18(data);
    return size;
}

// DUID: number of a dummy.
static int ReadDummyId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    s_Reader->mDummy = sequence->mDummies.Add("", number);
    return sizeof(number);
}

// DUNA: name of the dummy.
static int ReadDummyName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mDummy->SetName(data);
    return size;
}

// CAID: number of a camera.
static int ReadCameraId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    s_Reader->mCamera = sequence->mCameras.Add("", number);
    return sizeof(number);
}

// CANA: name of the camera.
static int ReadCameraName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mCamera->SetName(data);
    return size;
}

// POID: number of a pose.
static int ReadPoseId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    s_Reader->mPose = sequence->mPoses.Add("", number);
    return sizeof(number);
}

// PONA: name of the pose.
static int ReadPoseName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mPose->SetName(data);
    return size;
}

// MVID: number of a movie.
static int ReadMovieId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    s_Reader->mMovie = sequence->mMovies.Add("", number);
    return sizeof(number);
}

// MVNA: name of the movie.
static int ReadMovieName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mMovie->SetName(data);
    return size;
}

// PATH: a path.
static int ReadPath(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct PathChunk {
        tns::BE<int> mId;        // +0x00
        tns::BE<short> mUnk04;   // +0x04
    };

    PathChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    Event::Path* path = s_Reader->mSequence->GetPaths().Add("", chunk.mId);
    path->mUnk18 = chunk.mUnk04;
    s_Reader->mPath = path;
    return sizeof(chunk);
}

// PANA: name of the path.
static int ReadPathName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mPath->SetPathName(data);
    return size;
}

// POIN: a point of the path.
static int ReadPathPoint(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct PointChunk {
        tns::BE<float> mPosition[3];  // +0x00
        tns::BE<float> mRotY;         // +0x0C
    };

    PointChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    Event::Point point;
    point.mPosition.x = chunk.mPosition[0];
    point.mPosition.y = chunk.mPosition[1];
    point.mPosition.z = chunk.mPosition[2];
    point.mRotY = chunk.mRotY;
    s_Reader->mPath->AddPoint(point);
    return sizeof(chunk);
}

// ACID: number of an actor.
static int ReadActorId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    if (sequence->GetActors().Find(number) == 0) {
        s_Reader->mActor = sequence->GetActors().Add("", number);
    } else {
        s_Reader->mActor = 0;
    }
    return sizeof(number);
}

// ACNA: name of the actor.
static int ReadActorName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    if (s_Reader->mActor != 0) {
        s_Reader->mActor->SetName(data);
    }
    return size;
}

// STID: number of a string, the name of a sound or of a locator.
static int ReadStringId(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Sequence* sequence = s_Reader->mSequence;
    int number = tns::be_load<int>(data);
    if (sequence->mStrings.Find(number) == 0) {
        s_Reader->mString = sequence->mStrings.Add("", number);
    } else {
        s_Reader->mString = 0;
    }
    return sizeof(number);
}

// STNA: the text of the string.
static int ReadStringName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    if (s_Reader->mString != 0) {
        s_Reader->mString->SetName(data);
    }
    return size;
}

// CURV: number of a curve.
static int ReadCurve(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    int number = tns::be_load<int>(data);
    Event::Sequence* sequence = s_Reader->mSequence;
    atn::BezierCubicCurve curve;
    sequence->AddCurve(number, curve);
    s_Reader->mCurve = sequence->FindCurve(number);
    return sizeof(number);
}

// CVPT: a point of the curve.
static int ReadCurvePoint(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct CurvePointChunk {
        tns::BE<float> mX;  // +0x00
        tns::BE<float> mY;  // +0x04
    };

    CurvePointChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    atn::Vector3 point;
    point.x = chunk.mX;
    point.y = chunk.mY;
    point.z = 0.0f;
    s_Reader->mCurve->AddPoint(point);
    return sizeof(chunk);
}

// CUT: a cut.
static int ReadCut(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct CutChunk {
        tns::BE<int> mId;               // +0x00
        tns::BE<unsigned int> mFlags;   // +0x04
        tns::BE<int> mNextCut;          // +0x08
        tns::BE<int> mUnk0C;            // +0x0C
        tns::BE<int> mLength;           // +0x10
    };

    Event::Cut* cut = s_Reader->mSequence->AddCut();
    s_Reader->mCut = cut;
    s_Reader->mLabel = 0;
    s_Reader->mSection = 0;
    s_Reader->mChannel = 0;
    s_Reader->mAction = 0;
    s_Reader->mParam = 0;
    CutChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    cut->mId = chunk.mId;
    cut->mSkip = chunk.mFlags & 0xF;
    cut->mCinematic = chunk.mFlags & 0x10;
    cut->mNextCut = chunk.mNextCut;
    cut->mLength = chunk.mLength;
    return sizeof(chunk);
}

// CUFA: fades of the cut.
static int ReadCutFades(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct CutFadeChunk {
        tns::BE<short> mInEffect;     // +0x00
        tns::BE<short> mInDuration;   // +0x02
        tns::BE<short> mOutEffect;    // +0x04
        tns::BE<short> mOutDuration;  // +0x06
    };

    Event::Cut* cut = s_Reader->mCut;
    CutFadeChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    cut->mInEffect = chunk.mInEffect;
    cut->mInDuration = chunk.mInDuration;
    cut->mOutEffect = chunk.mOutEffect;
    cut->mOutDuration = chunk.mOutDuration;
    return sizeof(chunk);
}

// CUNA: name of the cut.
static int ReadCutName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mCut->SetName(data);
    return size;
}

// LABE: a label.
static int ReadLabel(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct LabelChunk {
        tns::BE<int> mId;     // +0x00
        tns::BE<int> mFrame;  // +0x04
    };

    LabelChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    Event::Label* label = s_Reader->mCut->AddLabel(chunk.mId);
    s_Reader->mLabel = label;
    s_Reader->mChannel = 0;
    s_Reader->mAction = 0;
    s_Reader->mParam = 0;
    label->mFrame = chunk.mFrame;
    return sizeof(chunk);
}

// LANA: name of the label.
static int ReadLabelName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mLabel->SetName(data);
    return size;
}

// SECT: a section.
static int ReadSection(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct SectionChunk {
        tns::BE<int> mId;      // +0x00
        tns::BE<short> mType;  // +0x04
    };

    SectionChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    Event::Section* section = s_Reader->mCut->AddSection(chunk.mType);
    s_Reader->mSection = section;
    s_Reader->mChannel = 0;
    s_Reader->mAction = 0;
    s_Reader->mParam = 0;
    section->mId = chunk.mId;
    section->mType = chunk.mType;
    return sizeof(chunk);
}

// SCNA: name of the section.
static int ReadSectionName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mSection->SetName(data);
    return size;
}

// CHAN: a channel.
static int ReadChannel(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct ChannelChunk {
        tns::BE<short> mType;   // +0x00
        tns::BE<short> mUnk02;  // +0x02
    };

    Event::Channel* channel = s_Reader->mSection->AddChannel();
    s_Reader->mChannel = channel;
    s_Reader->mAction = 0;
    s_Reader->mParam = 0;
    ChannelChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    channel->mType = chunk.mType;
    return sizeof(chunk);
}

// CHNA: name of the channel.
static int ReadChannelName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mChannel->SetName(data);
    return size;
}

// ACTI, ACT2: an action.
static int ReadAction(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct ActionChunk {
        tns::BE<short> mStartFrame;  // +0x00
        tns::BE<short> mFadeIn;      // +0x02
        tns::BE<short> mFadeOut;     // +0x04
        tns::BE<short> mEndFrame;    // +0x06
    };
    struct Action2Chunk {
        tns::BE<short> mStartFrame;  // +0x00
        tns::BE<short> mFadeIn;      // +0x02
        tns::BE<short> mFadeOut;     // +0x04
        tns::BE<short> mEndFrame;    // +0x06
        tns::BE<int> mUnk08;         // +0x08
    };

    Event::Action* action = s_Reader->mChannel->AddAction(-1);
    s_Reader->mAction = action;
    s_Reader->mParam = 0;
    if (id == 'ACT2') {
        Action2Chunk chunk;
        memcpy(&chunk, data, sizeof(chunk));
        action->mStartFrame = chunk.mStartFrame;
        action->mFadeIn = chunk.mFadeIn;
        action->mFadeOut = chunk.mFadeOut;
        action->mEndFrame = chunk.mEndFrame;
        return sizeof(chunk);
    } else {
        ActionChunk chunk;
        memcpy(&chunk, data, sizeof(chunk));
        action->mStartFrame = chunk.mStartFrame;
        action->mFadeIn = chunk.mFadeIn;
        action->mFadeOut = chunk.mFadeOut;
        action->mEndFrame = chunk.mEndFrame;
        return sizeof(chunk);
    }
}

// ATNA: name of the action.
static int ReadActionName(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    s_Reader->mAction->SetName(data);
    return size;
}

// PARA: a parameter of the action.
static int ReadParam(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct ParamChunk {
        tns::BE<unsigned int> mId;  // +0x00
        tns::BE<int> mValue;        // +0x04
    };

    Event::Action* action = s_Reader->mAction;
    ParamChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    Event::Param* param = action->FindParam(chunk.mId);
    if (param != 0) {
        param->mValue.mInt = chunk.mValue;
        // The type of the value depends on another parameter.
        const ActionType* type = FindActionType(action->mChannel->mType);
        if (type->mSelector >= 0) {
            int variant = action->GetParamInt(type->mSelector);
            int index = action->GetParamIndex(chunk.mId);
            param->mType = type->mVariants[variant][index].mType;
        }
    }
    s_Reader->mParam = param;
    return sizeof(chunk);
}

// PAST: a parameter that names a motion.
static int ReadMotionParam(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    Event::Action* action = s_Reader->mAction;
    unsigned int paramId = tns::be_load<unsigned int>(data);
    int motion = db::GetMotionIdFromMotionName(data + sizeof(paramId));
    Event::Param* param = action->FindParam(paramId);
    if (param != 0) {
        param->mValue.mInt = motion;
    }
    s_Reader->mParam = param;
    return size;
}

// FORC: a key of the curve of the action.
static int ReadForcePoint(unsigned int id, unsigned int size, const char* data, SequenceReader* reader) {
    struct ForceChunk {
        tns::BE<float> mRate;   // +0x00
        tns::BE<float> mForce;  // +0x04
    };

    Event::Action* action = s_Reader->mAction;
    ForceChunk chunk;
    memcpy(&chunk, data, sizeof(chunk));
    Event::Action::ForcePoint point;
    point.mRate = chunk.mRate;
    point.mForce = chunk.mForce;
    action->AddForcePoint(point);
    return sizeof(chunk);
}

// Calls the function of a chunk; -1 if there is none.
static int ReadChunk(const ChunkHeader& header, const char* data, SequenceReader* reader) {
    int i;
    int used = -1;
    for (i = 0; i < (int)(sizeof(sChunkEntries) / sizeof(sChunkEntries[0])); i++) {
        const ChunkEntry& entry = sChunkEntries[i];
        if (entry.mFunction != 0 && entry.mId == header.mId) {
            used = sChunkEntries[i].mFunction(header.mId, header.mSize, data, reader);
            break;
        }
    }
    return used;
}

static void ReadChunks(const char* data, int size, SequenceReader* reader) {
    const char* p = data;
    while (p - data < size) {
        ChunkHeader header = {0, 0};
        memcpy(&header, p, sizeof(header));
        p += sizeof(header);
        int used = ReadChunk(header, p, reader);
        if (used == -1) {
            used = header.mSize;
        }
        p += used;
    }
}

namespace Event {

void Sequence::CreateFromBinary(const char* name, unsigned long direct) {
    mFlag.mReadAtOnce = direct;
    if (mFlag.mReadAtOnce == 1) {
        mFileBuffer = atn::FileReadBuffer(name, mFileSize, false);
        if (CreateFromFileData()) {
            mState = STATE_LOADED;
        } else {
            mState = STATE_ERROR;
        }
        FreeFile();
        MarkUnusedActors();
    } else {
        mFile.LoadRequest(name);
        mState = STATE_LOADING_BIN;
    }
}

bool Sequence::CreateFromFileData() {
    if (GetFileSize() == 0) {
        return false;
    }
    if (s_Reader != 0) {
        return false;
    }
    s_Reader = new (MEMORY_TAG_4, "", "", 0) SequenceReader;
    s_Reader->mSequence = this;
    ReadChunks(GetFileData(), GetFileSize(), s_Reader);
    delete s_Reader;
    s_Reader = 0;
    ConvertOldActions(this);
    return true;
}

}  // namespace Event
