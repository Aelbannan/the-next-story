#ifndef GMK_RANDOMMERCHANT_H
#define GMK_RANDOMMERCHANT_H

#include "GameMessage.h"
#include "GimmickCommon.h"
#include "atn/EfpFile.h"
#include "atn/SoundHandle.h"
#include "atn/static_string.h"

class RandomMerchantChara;

namespace gmk {

// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class RandomMerchant : public GimmickCommon {
public:
    // Values of mMerchantState. Names descriptive, from the flags mTalkFlag and mTimeOverFlag.
    enum { MERCHANT_NONE = 0, MERCHANT_HIDDEN = 1, MERCHANT_WAIT = 2, MERCHANT_TALK = 3, MERCHANT_TIME_OVER = 4 };
    // A merchant, a line CHARA_SET of the file. sizeof 0x29C. The name is descriptive.
    struct CharaSet {
        CharaSet()
            : mMotionNo(-1), mGimmickId(0), mChara(0), mGimmick(0), mMessageNo(0), mTalkFlag(-1), mTimeOverFlag(-1) {}

        atn::static_string<128, char> mCharaFile;      // +0x000, csv CHARA_SET
        atn::static_string<128, char> mUnk80;          // +0x080, never used
        atn::static_string<128, char> mMotionFile[3];  // +0x100
        int mMotionNo;                                 // +0x280
        int mGimmickId;                                // +0x284, csv CHARA_SET
        RandomMerchantChara* mChara;                   // +0x288
        GimmickCommon* mGimmick;                       // +0x28C
        int mMessageNo;                                // +0x290, csv CHARA_SET
        int mTalkFlag;                                 // +0x294, csv CHARA_SET
        int mTimeOverFlag;                             // +0x298, csv CHARA_SET
    };

    // A line APPEAR_POS of the file. sizeof 0x18. The name is descriptive.
    struct AppearPos {
        atn::Vector3 mPos;  // +0x00
        atn::Vector3 mRot;  // +0x0C
    };

    void SetItem(int itemId, int num, int price);  // inlined in Execute, name is descriptive

    static RandomMerchant* SetTask(atn::Task* parent, int id, int no);  // 0x804310B0

    RandomMerchant(atn::Task* parent, int id, int no);  // 0x8043119C
    virtual ~RandomMerchant();                          // 0x80431388
    virtual bool Query();                               // 0x80431458
    virtual void Execute();                             // 0x80431774
    virtual void Draw();                                // 0x80432390
    virtual bool IsLoadingResource();                   // 0x80432394
    virtual void ParseFile();                           // 0x8043239C
    virtual void Start();                               // 0x80431760
    virtual atn::Model* GetCurrentModel() { return &mModel; }  // 0x80432CE8
    virtual int ScriptTrigger(ScriptParam* param);      // 0x80432728
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);  // 0x804328B8
    virtual void Operate(CharaTask* chara);             // 0x804329BC
    virtual bool IsActive();                            // 0x80432898
    virtual int GetInfo(int kind);                      // 0x80432C38
    virtual void SetGimmickState(int state);            // 0x80432840

protected:
    atn::Model mModel;         // +0x00F4
    atn::EfpFile mEfp;         // +0x04C4
    atn::Vector3 mUnk4D0;      // +0x04D0, never used
    int mMerchantState;        // +0x04DC
    atn::Vector3 mDirection;   // +0x04E0
    int mIsLoadRequested;      // +0x04EC
    int mCharaIndex;           // +0x04F0
    int mCharaNum;             // +0x04F4
    CharaSet mCharaSet[16];    // +0x04F8
    int mItem;                 // +0x2EB8
    int mItemNum;              // +0x2EBC
    int mPrice;                // +0x2EC0
    AppearPos mAppearPos[16];  // +0x2EC4
    int mAppearPosNum;         // +0x3044
    int mAppearTimer;          // +0x3048
    int mAppearBrank;          // +0x304C
    int mFirstAppearTime;      // +0x3050
    int mTimeLimitTimer;       // +0x3054
    int mTimeLimit;            // +0x3058
    float mAppearLengthMax;    // +0x305C, csv APPEAR_LENGTH
    float mAppearLengthMin;    // +0x3060, csv APPEAR_LENGTH
    int mIsInTime;             // +0x3064, 1: spoken to before the time was over; never read
    GameMessage mMessage;      // +0x3068
    atn::SoundHandle mSound;   // +0x30A0
};

}  // namespace gmk

#endif  // GMK_RANDOMMERCHANT_H
