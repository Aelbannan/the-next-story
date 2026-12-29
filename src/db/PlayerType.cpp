#include "db/CharaParam.h"

// The file name is descriptive.

enum { NUM_CHARA_IDS = 18 };

// Index: PLAYER_TYPE_. PLAYER_TYPE_QUARK_SCABBARD and the types 15 to 17 are other looks of Quark and Elza.
static const int sCharaIds[NUM_CHARA_IDS] = {
    db::CHARA_ID_ELZA,
    db::CHARA_ID_KANAN,
    db::CHARA_ID_QUARK,
    db::CHARA_ID_SEIREN,
    db::CHARA_ID_YURIS,
    db::CHARA_ID_MANAMIA,
    db::CHARA_ID_JACKAL,
    db::CHARA_ID_TRISTA,
    db::CHARA_ID_TASHA,
    db::CHARA_ID_AL,
    db::CHARA_ID_KANAN_TORN_DRESS,
    db::CHARA_ID_LOTTA,
    db::CHARA_ID_KANAN_BALL_DRESS,
    db::CHARA_ID_QUARK_SCABBARD,
    db::CHARA_ID_LOTTA_DG019,
    db::CHARA_ID_ELZA_MARK,
    db::CHARA_ID_ELZA_DARK_BLUE_MARK,
    db::CHARA_ID_ELZA_DARK_WHITE_MARK,
};
// The same for the multiplayer mode.
static const int sOtherCharaIds[NUM_CHARA_IDS] = {
    db::CHARA_ID_MP_ELZA,
    db::CHARA_ID_MP_KANAN,
    db::CHARA_ID_MP_QUARK,
    db::CHARA_ID_MP_SEIREN,
    db::CHARA_ID_MP_YURIS,
    db::CHARA_ID_MP_MANAMIA,
    db::CHARA_ID_MP_JACKAL,
    db::CHARA_ID_MP_TRISTA,
    db::CHARA_ID_MP_TASHA,
    0, 0, 0, 0, 0,
    db::CHARA_ID_MP_TRISTA,
    0, 0, 0,
};

namespace db {

int GetCharaIdFromPlayerType(int type) { return sCharaIds[type]; }

int GetPlayerTypeFromCharaId(int id) {
    for (int i = 0; i < NUM_CHARA_IDS; i++) {
        if (id == sCharaIds[i]) {
            if (i >= 15 && i <= 17) {
                return PLAYER_TYPE_ELZA;
            }
            if (i == PLAYER_TYPE_QUARK_SCABBARD) {
                return PLAYER_TYPE_QUARK;
            }
            return i;
        }
    }
    if (id == CHARA_ID_KANAN_DG016) {
        return PLAYER_TYPE_KANAN;
    }
    if (id == CHARA_ID_KANAN_TORN_DRESS_2) {
        return PLAYER_TYPE_AL;
    }
    for (int i = 0; i < NUM_CHARA_IDS; i++) {
        if (id == sOtherCharaIds[i]) {
            return i;
        }
    }
    return -1;
}

}  // namespace db
