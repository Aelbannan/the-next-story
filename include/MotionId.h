#pragma once
#ifndef MOTIONID_H
#define MOTIONID_H

// Numbers of the motions of the characters, the indexes of the table of names in db/MotionTable.cpp. The files of the
// characters (*.chr, *.mchr) give each number a motion by that name.
// That there is an unnamed enum in MOTION_ID is proven by the RTTI text "MOTION_ID::@enum$24281control_appear_cpp";
// whether MOTION_ID is a namespace or a class is not known. The enumerators are the names of the table, which is why
// they are taken for the real ones. Words in 「」 are remarks of the developers about the motion in
// motion_command_common.csv, chara_motion_param.csv and the files mc_*.csv; all other remarks are descriptive.
// A "? :" with two neighbouring motions matches the game only with enumerators; plain numbers would be calculated.
namespace MOTION_ID {
enum {
    // Waits. The letter behind the action is the weapon: G crossbow, M magic, N none, S sword, T two swords.
    CH_WTG00 = 0, CH_WTM00, CH_WTN00, CH_WTS00, CH_WTT00, CH_WTS00_02,
    CH_WTN00_02,    // file of pc003
    CH_WTA00A,      // 「居眠り・ループ」, dozes
    CH_WTA00B,      // 「居眠り・驚いて起きる」, wakes up with a start
    CH_WTA02, CH_WTN02,
    CH_WTA02_01,    // 「扉を蹴り開ける」, kicks a door open
    CH_WTN02_01,    // the same file
    CH_WTA02_02, CH_WTN02_02, CH_WTA02_04, CH_WTA02_05, CH_WTA08,
    // Walks, runs slowly (RS), runs (RN) and crouches (CR, descriptive).
    CH_WKG00,       // 「ボウガン歩き」
    CH_WKM00,       // 「魔法歩き」
    CH_WKN00,       // 「歩き」
    CH_WKS00,       // 「剣歩き」
    CH_WKT00,       // 「二刀流歩き」
    CH_WKN00_02,
    CH_RSG00,       // 「ボウガン小走り」
    CH_RSM00,       // 「魔法小走り」
    CH_RSN00,       // 「小走り」
    CH_RSS00,       // 「剣小走り」
    CH_RST00, CH_RSN00_02, CH_RNG00,
    CH_RNM00,       // 「魔法走り」
    CH_RNN00,
    CH_RNS00,       // 「剣走り」
    CH_RNT00,       // 「二刀流走り」
    CH_RNN01,       // 「エルザ走り」
    CH_RNN00_02, CH_CRG00, CH_CRG01, CH_CRM00, CH_CRN00, CH_CRS00, CH_CRT00,
    // Appearance, death, damage.
    CH_APA00A,      // appears (descriptive)
    CH_APA00B,      // end of the appearance (descriptive), value proven by the RTTI text
    CH_APA01,
    CH_DDA00A,      // 「死亡・ダウン」, also 「吹っ飛び死亡（入り）」
    CH_DDA00A01,    // 「ダメージ吹き飛び・ダウン」
    CH_DDA00A02,    // 「地底の女王に飛ばされた版」, thrown away by the Queen
    CH_DDA00B, CH_DDA00B02,
    CH_DMA00,       // 「ダメージ」
    CH_DMA00_01,    // 「ダメージ　バリエーション」
    CH_DMA01,       // 「ダメージ強」
    CH_DMA01_02,
    CH_DMA02,       // 「ダメージ後ろ」, hit from behind
    CH_DMA03A,      // 「ダメージ吹っ飛び」, is knocked away
    CH_DMA03A01,    // 「ダメージ吹き飛び・ダウン」
    CH_DMA03A02,    // 「地底の女王に飛ばされた版」
    CH_DMA03B,      // 「ダメージ吹っ飛び・起き上がり」, gets up
    CH_DMA03B02, CH_DMA04A,
    CH_DMA04B,      // 「壁吹っ飛び・起き上がり」, gets up after a wall
    CH_DMA04C,      // 「壁吹っ飛び・撃ちつけ」, hits a wall
    CH_DMA04D,
    // Actions with the scenery.
    CH_GMA04,       // 「自動で遮蔽物を乗り越える（前）」, climbs over cover, forward
    CH_GMA05,       // 「自動で遮蔽物を乗り越える（後）」, backward
    CH_GMA06,       // 「ガード乗り越える（左）」, left
    CH_GMA07,       // 「ガード乗り越える（右）」, right
    CH_ASA00,
    CH_ASA08,       // 「揺れ・前のめりに転倒」, falls when the ground shakes
    CH_ASA13,       // 「痣が光る」, the mark shines
    CH_AMA08,       // 「揺れ・走りから転倒」, the same from running
    CH_IMA00,       // 「くぐる」, passes under something
    CH_IMA01,       // 「輪くぐり」, jumps through a ring
    CH_IMA02L,      // 「壁沿いを移動(左)」, along a wall
    CH_IMA02R,      // 「壁沿いを移動(右)」
    CH_IMA02W,
    CH_IMA03,       // 「くびれた通路を移動」, narrow passage
    CH_IMA05,       // 「看板に頭をぶつける」, hits its head on a sign
    CH_IMA05_02,
    CH_IMA08,       // 「揺れて、壁に手を付き立ち止まる(右)」
    CH_IMA08_01,    // 「おっとっとで耐える　前」, keeps its balance, forward
    CH_IMA08_02,    // 「おっとっとで耐える　後」, backward
    CH_IMA11,
    CH_IMN10_00,    // ladder, 「足元のハシゴを降りる（降り始め）」
    CH_IMN10_01,    // 「ハシゴ・登り始め」
    CH_IMN10_02,
    CH_IMN10_03,    // 「ハシゴ・登り降り中（ループ）」
    CH_IMN10_04,    // 「ハシゴ・登り終わり」
    CH_IMN10_05,    // 「ハシゴ・降り終わり」
    CH_IMA12_00,    // 「おっとっと歩き」
    CH_IMN13,
    CH_MSN005,      // 「泳ぐ・待機」, swims on the spot
    CH_MSN000,      // 「泳ぐ・移動」
    CH_UDN01_02,    // 「飛び込み水しぶき」, dive into water
    CH_IOA00,       // 「遮蔽物乗り越え」
    CH_IOA01,       // 「ダイブ」
    CH_IOS03, CH_ITA01, CH_ITA04, CH_ITN03,
    // Magic, cannonballs.
    CH_SKM00A, CH_SKM00B, CH_SKM00C,
    CH_SKM00D,      // 「大魔法・着地」
    CH_SKM01, CH_SKM00_02,
    CH_THC00,       // 「砲弾拾う」, picks up a cannonball
    CH_THC01,
    CH_THC02,       // 「砲弾構え歩き」
    CH_THC03,       // 「投げ構え」
    CH_THC04,       // 「砲弾投げる」
    // Townspeople.
    CH_PSN_RAND00, CH_PSN_RAND01, CH_PSN_RAND02, CH_PSN_RAND03, CH_PSN_MEET00B, CH_PSN_MEET00D, CH_PSN_MEET00E,
    CH_PSN_MEET01A, CH_PSN_MEET01B, CH_PSN_MEET01C, CH_PSN_MEET01D, CH_PSN_MEET01E, CH_PSN_MEET02B,
    CH_PSN_MEET03A, CH_PSN_MEET03B, CH_PSN_MEET03C, CH_PSN_MEET04A, CH_PSN_MEET04B, CH_PSN_MEET04C, CH_PMN_12A_00,
    CH_PMN_12B_00, CH_PMN_12C_00, CH_PMN_12A_01, CH_PMN_12B_01, CH_PMN_12C_01, CH_PSN00_08, CH_ASN05_00,
    CH_CHASE_00, CH_CHASE_01,
    CH_PMN_10_03,   // 「バナナ」, slips on a banana
    CH_PSN_03F, CH_PSN_03B, CH_PSN_03L, CH_PSN_03R, CH_PMN_03_01L, CH_PMN_03_01R,
    CH_PMN_03_04, CH_PCN_40_00A, CH_PCN_40_00B, CH_PCN_40_00C, CH_PCN_40_01A, CH_PCN_40_01B, CH_PCN_40_01C,
    CH_PCN_40_02, CH_PCN_40_03,
    // Faces.
    CH_FACE01, CH_FACE02, CH_FACE03, CH_FACE04, CH_FACE05, CH_FACE_DFN00, CH_FACE_DFN00_01, CH_FACE_DFN00_02,
    CH_FACE_DFT00, CH_FACE_DFT00_01, CH_FACE_ANG00, CH_FACE_ANG00_01, CH_FACE_ANG01, CH_FACE_ANG01_01,
    CH_FACE_DMG00, CH_FACE_DMG00_01, CH_FACE_DMG01, CH_FACE_DMG01_01, CH_FACE_SAD00, CH_FACE_SAD00_01,
    CH_FACE_SAD01, CH_FACE_SAD01_01, CH_FACE_SML00, CH_FACE_SML00_01, CH_FACE_SML01, CH_FACE_SML01_01,
    CH_FACE_SML02, CH_FACE_SML02_01, CH_FACE_SML03, CH_FACE_SML03_01, CH_FACE_SUP00, CH_FACE_SUP00_01,
    CH_FACE_SUP01, CH_FACE_SUP01_01, CH_FACE_KIS00, CH_FACE_KIS00_01, CH_FACE_OMK00, CH_FACE_OMK00_01,
    CH_FACE_OMK01, CH_FACE_OMK01_01, CH_FACE_SPF00, CH_FACE_SPF00_01, CH_FACE_DFB00, CH_FACE_DFB00_01,
    CH_FACE_FER00, CH_FACE_FER00_01, CH_FACE_QUE00, CH_FACE_QUE00_01, CH_FACE_PER00, CH_FACE_PER00_01,
    // Shapes of the mouth.
    CH_LIP_A, CH_LIP_I, CH_LIP_U, CH_LIP_E, CH_LIP_O, CH_LIP_N,
    // Slots that each character fills with waiting motions of its own.
    CH_SWAP01, CH_SWAP02, CH_SWAP03, CH_SWAP04, CH_SWAP05, CH_SWAP06, CH_SWAP07, CH_SWAP08, CH_SWAP09, CH_SWAP10,
    CH_SWAP11, CH_SWAP12, CH_SWAP13, CH_SWAP14, CH_SWAP15, CH_SWAP16, CH_SWAP17, CH_SWAP18, CH_SWAP19, CH_SWAP20,
    // Slots for the AI scripts and for the events.
    CH_AI01, CH_AI02, CH_AI03, CH_AI04,
    CH_C_EVENT, CH_EV01, CH_EV02, CH_EV03, CH_EV04, CH_EV05, CH_EV06, CH_EV07, CH_EV08, CH_EV09, CH_EV10, CH_EV11,
    CH_EV12, CH_EV13, CH_EV14, CH_EV15, CH_EV16, CH_EV17, CH_EV18, CH_EV19, CH_EV20, CH_EV21, CH_EV22, CH_EV23,
    CH_EV24, CH_EV25, CH_EV26, CH_EV27, CH_EV28, CH_EV29, CH_EV30, CH_EV31, CH_EV32, CH_EV33, CH_EV34, CH_EV35,
    CH_EV36, CH_EV37, CH_EV38, CH_EV39, CH_EV40, CH_EV41, CH_EV42, CH_EV43, CH_EV44, CH_EV45, CH_EV46, CH_EV47,
    CH_EV48, CH_EV49, CH_EV50, CH_EV51, CH_EV52, CH_EV53, CH_EV54, CH_EV55, CH_EV56, CH_EV57, CH_EV58, CH_EV59,
    CH_EV60, CH_EV61, CH_EV62, CH_EV63, CH_EV64, CH_EV65, CH_EV66, CH_EV67, CH_EV68, CH_EV69, CH_EV70, CH_EV71,
    CH_EV72, CH_EV73, CH_EV74, CH_EV75, CH_EV76, CH_EV77, CH_EV78, CH_EV79, CH_EV80,
    // Attacks and skills of an enemy, every character has other files for them.
    CH_SK01A, CH_SK01B, CH_SK01C, CH_SK02A, CH_SK02B, CH_SK02C, CH_SK03A, CH_SK03B, CH_SK03C, CH_SK03D, CH_SK03E,
    CH_SK04A, CH_SK04B, CH_SK04C, CH_SK05A, CH_SK05B, CH_SK05C, CH_SKN_CALL00,
    // Waits in a battle (descriptive).
    CH_WTG01, CH_WTM01, CH_WTN01, CH_WTS01, CH_WTT01,
    // Attacks.
    CH_ATS00,       // 「攻撃　剣」
    CH_ATS00_02,    // 「攻撃バリエーション　剣」
    CH_ATS00L,      // 「攻撃左　剣」
    CH_ATS00R,      // 「攻撃右　剣」
    CH_ATS00BL,     // 「攻撃左後ろ　剣」
    CH_ATS00BR,     // 「攻撃右後ろ　剣」
    CH_ATS01,       // 「飛び攻撃乗り越え」 or 「飛び攻撃・剣」
    CH_ATS02,       // 「飛び攻撃低」, 「ダッシュ斬り」
    CH_ATS03,       // 「乗り越え斬り」
    CH_ATS04,       // 「壁張り付き攻撃」
    CH_ATS06,
    CH_ATS07,       // 「連続攻撃　剣」
    CH_ATS08_00,    // 「マニュアル攻撃１発目」
    CH_ATS08_01,    // 「マニュアル攻撃２発目」
    CH_ATA07,       // 「壁際攻撃　剣」
    CH_ATD00,       // 「攻撃　逆手剣」
    CH_ATD01,       // file of CH_ATS01, the same for 02 to 04
    CH_ATD02, CH_ATD03, CH_ATD04,
    CH_ATT00,       // 「攻撃　二刀流」
    CH_IMS06A,      // 「壁垂直走り　剣」, runs up a wall
    CH_IMS06B,      // 「壁垂直走りからの斬り　剣」
    CH_IMS06C,      // 「壁垂直走りから降りる　剣」
    CH_ATS09_00,    // 「とどめ斬り」
    CH_ATS09_01,    // 「とどめ斬り」
    CH_ATS09_02,    // 「とどめ斬り」
    CH_DDS09_00, CH_DDS09_02, CH_SKS01A, CH_SKS01B, CH_SKS11, CH_SKS11_01,
    CH_ASS18,       // 「スキル獲得」, gets a skill
    CH_ASA19,
    CH_ASA19_01,    // 「テンションMAX」
    CH_ASA19_02, CH_ASA19_03, CH_ASA19_04, CH_ATG00_C, CH_ATG01_C, CH_ATG00_HL, CH_ATG00_HR, CH_ATG00_HCL,
    CH_ATG00_HCR, CH_ATG00_HCUL, CH_ATG00_HCUR,
    // Behind cover (descriptive): HC crouching, HS standing.
    CH_HCG00, CH_HCG01, CH_HCG02, CH_HCG03, CH_HCG04, CH_HCG05, CH_HCG06, CH_HCG07, CH_HCM00, CH_HCM01, CH_HCM02,
    CH_HCM03, CH_HCM04, CH_HCM05, CH_HCM06, CH_HCM07, CH_HCS00, CH_HCS01, CH_HCS02, CH_HCS03, CH_HCS04, CH_HCS05,
    CH_HCS06, CH_HCS07, CH_HCT00, CH_HCT01, CH_HCT02, CH_HCT03, CH_HCT04, CH_HCT05, CH_HCT06, CH_HCT07, CH_HSG00,
    CH_HSG01, CH_HSG02, CH_HSG03, CH_HSG04, CH_HSG05, CH_HSM00, CH_HSM01, CH_HSM02, CH_HSM03, CH_HSM04, CH_HSM05,
    CH_HSS00, CH_HSS01, CH_HSS02, CH_HSS03, CH_HSS04, CH_HSS05, CH_HSS08, CH_HSS09, CH_HSS10, CH_HST00, CH_HST01,
    CH_HST02, CH_HST03, CH_HST04, CH_HST05,
    // Guards.
    CH_GDS00, CH_GDS01, CH_GDS00_01, CH_GDS01_01, CH_GDT00, CH_GDT01,
    CH_GMS00,       // 「ガード移動 前」
    CH_GMS01,       // 「ガード移動 後」
    CH_GMS02,       // 「ガード移動 右」, elsewhere 「左」
    CH_GMS03,       // 「ガード移動 左」, elsewhere 「右」
    CH_GMS00_01,    // 「盾ガード移動 前」, with a shield
    CH_GMS01_01,    // 「盾ガード移動 後」
    CH_GMS02_01,    // 「盾ガード移動 右」
    CH_GMS03_01,    // 「盾ガード移動 左」
    CH_GMT00,       // 「二刀流ガード移動 前」
    CH_GMT01,       // 「二刀流ガード移動 後」
    CH_GMT02,       // 「二刀流ガード移動 右」
    CH_GMT03,       // 「二刀流ガード移動 左」
    CH_SKA06,       // 「ガードカウンター」
    // More damage.
    CH_DMA05A,      // 「落下する・突き落とされる(正面から)」
    CH_DMA05B,      // 「落下する・突き落とされる(背後から)」
    CH_DMA05C,
    CH_DMA05D,      // file of CH_DMA03A
    CH_DMA06A02, CH_DMA06B02,
    CH_DMA06A03,    // 「クラクラ開始」, dizzy
    CH_DMA06B03,    // 「クラクラ中」
    CH_DMA06C03,    // 「クラクラ終了」
    CH_DMA09,
    CH_DMA12,       // 「攻撃はじかれ」, its attack is parried
    CH_DMA12_01,    // 「攻撃はじかれ」
    CH_DMA04A_01, CH_DMA04B_01,
    CH_DMA09A,      // 「ぴより・入り」, stunned
    CH_DMA09B,      // 「ぴより・ループ」
    CH_DMA09C,      // 「ぴより・終わり」
    CH_DMA09_03, CH_DMT03B,
    CH_DDT00A,      // 「吹っ飛び死亡（入り）　二刀流」
    CH_DDT00B,
    CH_MSN005_01,   // 「もがきながら泳ぐ 待機」, swims struggling
    CH_MSN000_01,   // 「もがきながら泳ぐ 移動」
    CH_AVA02,       // 「バク宙して回避」, 「バックステップ」
    CH_ITA00, CH_ITA02,
    CH_DMA16,       // 「ギャザリング引っ張られる」
    CH_GMN04, CH_GMN05, CH_RIDE_WTS_03, CH_RIDE_RNN_00, CH_RIDE_ASS_16, CH_CARRY01, CH_CARRY02,
    // Clings to an edge, 「クリフハンガー」 of map_motion_table.csv.
    CH_MCN002,
    CH_MCN003,      // 「クリフハンガー左移動」
    CH_MCN004,      // 「クリフハンガー手すり乗り越えてぶら下がる」
    CH_MCN004_02,   // the same remark
    CH_MCN005,
    CH_MCN006,      // 「クリフハンガー１段飛び越してつかむ」
    CH_MCN007,      // 「クリフハンガー登りきり」
    CH_MCN002_01,
    CH_MCN003_01,   // 「クリフハンガーもも上げ左移動」
    CH_MCN005_01,
    CH_MCN006_01,   // 「クリフハンガー耐える」
    CH_IMA01_01,    // 「梁をくぐる」, under a beam
    CH_IMA03_01,    // 「二本のロープを通り抜ける」, between two ropes
    // Climbs a wall.
    CH_MWN02,       // 「壁登り・下」
    CH_MWN03,       // 「壁登り・上」
    CH_MWN04,       // 「壁登り・開始」
    CH_MWN05,
    CH_MWN07,       // 「壁登り・終了」
    CH_IMA15_00,    // 「四つんばい移動・入り」, crawls
    CH_IMA15_01,    // 「四つんばい移動・ループ」
    CH_IMA15_02,    // 「四つんばい移動・終り」
    CH_IMS06B_01,   // 「飛び乗って刺す(サカサガニ用)」
    CH_IOS04,       // 「飛び乗って剣を突き刺して降りる」
    CH_DMN00,
    CH_IOS04_01,    // 「飛び乗って刺す(クラーケン用)」
    CH_IOS04_02,    // 「飛び乗って刺す(サカサガニ用)」
    CH_ASN16_00, CH_DMA10A, CH_DMA10B,
    CH_IOS04_08,    // 「飛び乗って刺す(繭の魔神)」
    CH_IMS16_00,    // 「ブロック駆け登る」
    CH_IMS16_01,    // 「ブロックからブロックへジャンプ」
    CH_IOS04_05, CH_IOS04_09, CH_DMA17,
    // With one certain enemy or gimmick, see the bits MOTION_FLAG_ in db/MapTable.h.
    CH_IOA05A,
    CH_IOA05B,      // 「キャラを引きずる」, drags a character
    CH_IOA06A, CH_IOA06B, CH_IOA07A,
    CH_IOA07B,      // 「かみつかれる（マウント）」, is bitten
    CH_IOA07C,      // 「かみつかれる（攻撃される）」
    CH_IOA07D,      // 「かみつかれる（回避する）」
    CH_IOA08A,      // 「投げられる」, is thrown
    CH_IOA08B,      // 「投げられる（砲弾持ち状態）」
    CH_IOA08C,      // 「くるっと回って投げられ解除」
    CH_IOA08D,      // 「蹴って後ろに飛ぶ」
    CH_DMN02, CH_IOA09A, CH_IOA09B, CH_IOA10A, CH_IOA10B, CH_IOA10C, CH_IOA11A, CH_IOA11B, CH_IOA11C, CH_IOA12_01,
    CH_IOA12_02,
    CH_ACS01_01,    // 「棺から出てくる（味方）」, out of a coffin
    CH_ACS01_02,    // 「棺から出てくる（味方）」
    CH_ACS01A, CH_ACS01B, CH_ACS01C_01, CH_ACS01C_02, CH_ACS10, CH_DMN01,
    CH_AES02A,      // 「扉こじ開け・剣を差し込む」, pries a door open
    CH_AES02B,      // 「扉こじ開け・剣をギシギシ」
    CH_AES02C,      // 「扉こじ開け・破壊完了」
    NUM_MOTIONS  // descriptive
};
}  // namespace MOTION_ID

// Numbers of the motions of the gimmicks, the second table in db/MotionTable.cpp. They count from 0 again. The
// enumerators are the names of the table, the name of the namespace is descriptive (after MOTION_ID).
namespace GIMMICK_MOTION_ID {
enum {
    GM_ACT01 = 0, GM_ACT02, GM_ACT03, GM_ACT04, GM_ACT05, GM_ACT06, GM_ACT07, GM_ACT08, GM_ACT09, GM_ACT10,
    GM_EV01, GM_EV02, GM_EV03, GM_EV04, GM_EV05, GM_EV06, GM_EV07, GM_EV08, GM_EV09, GM_EV10, GM_EV11, GM_EV12,
    GM_EV13, GM_EV14, GM_EV15, GM_EV16, GM_EV17, GM_EV18, GM_EV19, GM_EV20, GM_EV21, GM_EV22, GM_EV23, GM_EV24,
    GM_EV25, GM_EV26, GM_EV27, GM_EV28, GM_EV29, GM_EV30, NUM_GIMMICK_MOTIONS  // descriptive
};
}  // namespace GIMMICK_MOTION_ID

#endif  // MOTIONID_H
