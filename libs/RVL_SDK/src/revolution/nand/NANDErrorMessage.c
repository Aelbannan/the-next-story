#include <revolution/IPC.h>
#include <revolution/NAND.h>
#include <revolution/OS.h>
#include <revolution/SC.h>

typedef void (*NANDErrorCallback)(s32 result);

// Which console the messages are for
typedef enum {
    NAND_MESSAGE_DEFAULT,
    NAND_MESSAGE_EUROPE,
    NAND_MESSAGE_CHINA_KOREA
} NANDMessageRegion;

typedef struct {
    s32 error;                   // at 0x0
    s32 region;                  // at 0x4
    const char* const* messages; // at 0x8, by SCLanguage
} NANDErrorMessage;

// Errors with a message; the table below has them in the same order for each region.
// The game adds this number as a u8; that it is a constant variable and not a macro is inferred from that.
static const u8 NAND_MESSAGE_ERROR_MAX = 7;

static NANDErrorCallback NANDErrorFunc = NULL;

// clang-format off

// IPC_RESULT_MAXBLOCKS
static const char* const sUnk80764990[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの空き容量が異常です。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nThere is no more available space in\n"
    "Wii system memory. Refer to the Wii\n"
    "Operations Manual for details.",

    // SC_LANG_DE
    "\n\n\nDer Speicher der Wii-Konsole ist belegt.\n"
    "Bitte lies die Wii-Bedienungsanleitung,\n"
    "um weitere Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nIl n'y a pas assez d'espace libre\n"
    "dans la m\xE9moire de la console Wii.\n"
    "Veuillez vous r\xE9""f\xE9rer au Mode d'emploi\n"
    "de la Wii pour plus de d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nNo queda espacio libre en la memoria\n"
    "de la consola Wii. Consulta el manual\n"
    "de operaciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nNon c'\xE8 pi\xF9 spazio libero nella memoria\n"
    "della console Wii. Per maggiori\n"
    "informazioni, consulta il manuale di\n"
    "istruzioni della console Wii.",

    // SC_LANG_NL
    "\n\n\nEr is geen vrije ruimte meer in het\n"
    "interne geheugen van het Wii-systeem.\n"
    "Lees de handleiding voor meer informatie.",
};

// IPC_RESULT_MAXBLOCKS (Europe)
static const char* const sUnk807649AC[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの空き容量が異常です。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nThere is no more available space in\n"
    "the Wii System Memory. Please refer to\n"
    "the Wii Operations Manual for details.",

    // SC_LANG_DE
    "\n\n\nDer Speicher der Wii-Konsole ist belegt.\n"
    "Bitte lies die Wii-Bedienungsanleitung,\n"
    "um weitere Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nIl n'y a pas assez d'espace libre dans\n"
    "la m\xE9moire de la console Wii. Veuillez\n"
    "vous r\xE9""f\xE9rer au mode d'emploi Wii pour\n"
    "plus de d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nNo queda espacio libre en la memoria de\n"
    "la consola Wii. Consulta el manual de\n"
    "instrucciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nNon c'\xE8 pi\xF9 spazio libero nella memoria\n"
    "della console Wii. Per maggiori\n"
    "informazioni, consulta il manuale di\n"
    "istruzioni della console Wii.",

    // SC_LANG_NL
    "\n\n\nEr is geen vrije ruimte meer in het\n"
    "interne geheugen van het Wii-systeem.\n"
    "Lees de handleiding voor meer informatie.",
};

// IPC_RESULT_MAXBLOCKS (China, Korea)
static const char* const sUnk80888808[] = {
    // SC_LANG_JP
    "\n\nエラーコード４０５。\n"
    "\nWii本体保存メモリの空き容量が異常です。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\nError #405,\n"
    "\nThere is no more available space in\n"
    "Wii system memory. Refer to the Wii\n"
    "Operations Manual for details.",
};

// IPC_RESULT_MAXFILES
static const char* const sUnk807649C8[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの空きファイル数が異常です。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nThere is no more available space in\n"
    "Wii system memory. Refer to the Wii\n"
    "Operations Manual for details.",

    // SC_LANG_DE
    "\n\n\nDer Speicher der Wii-Konsole ist belegt.\n"
    "Bitte lies die Wii-Bedienungsanleitung,\n"
    "um weitere Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nIl n'y a pas assez d'espace libre dans\n"
    "la m\xE9moire de la console Wii. Veuillez\n"
    "vous r\xE9""f\xE9rer au Mode d'emploi de la Wii\n"
    "pour plus de d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nNo queda espacio libre en la memoria de\n"
    "la consola Wii. Consulta el manual de\n"
    "operaciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nImpossibile salvare altri dati nella\n"
    "memoria della console Wii. Per maggiori\n"
    "informazioni, consulta il manuale di\n"
    "istruzioni della console Wii.",

    // SC_LANG_NL
    "\n\n\nEr is geen ruimte meer beschikbaar\n"
    "in het interne geheugen van het\n"
    "Wii-systeem. Lees de handleiding voor\n"
    "meer informatie.",
};

// IPC_RESULT_MAXFILES (Europe)
static const char* const sUnk807649E4[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの空きファイル数が異常です。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nThere is no more available space in\n"
    "the Wii System Memory. Please refer to\n"
    "the Wii Operations Manual for details.",

    // SC_LANG_DE
    "\n\n\nDer Speicher der Wii-Konsole ist belegt.\n"
    "Bitte lies die Wii-Bedienungsanleitung,\n"
    "um weitere Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nIl n'y a pas assez d'espace libre dans\n"
    "la m\xE9moire de la console Wii. Veuillez\n"
    "vous r\xE9""f\xE9rer au mode d'emploi Wii pour\n"
    "plus de d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nNo queda espacio libre en la memoria de\n"
    "la consola Wii. Consulta el manual de\n"
    "instrucciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nImpossibile salvare altri dati nella\n"
    "memoria della console Wii. Per maggiori\n"
    "informazioni, consulta il manuale di\n"
    "istruzioni della console Wii.",

    // SC_LANG_NL
    "\n\n\nEr is geen ruimte meer beschikbaar\n"
    "in het interne geheugen van het\n"
    "Wii-systeem. Lees de handleiding voor\n"
    "meer informatie.",
};

// IPC_RESULT_MAXFILES (China, Korea)
static const char* const sUnk80888810[] = {
    // SC_LANG_JP
    "\n\nエラーコード４０６。\n"
    "\nWii本体保存メモリの空きファイル数が異常です。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\nError #406,\n"
    "\nThere is no more available space in\n"
    "Wii system memory. Refer to the Wii\n"
    "Operations Manual for details.",
};

// IPC_RESULT_CORRUPT
static const char* const sUnk80764A00[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリが壊れました。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nThe Wii system memory has been damaged.\n"
    "Refer to the Wii Operations Manual for\n"
    "details.",

    // SC_LANG_DE
    "\n\n\nDer Speicher der Wii-Konsole\n"
    "ist besch\xE4""digt. Bitte lies die\n"
    "Wii-Bedienungsanleitung, um weitere\n"
    "Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nLa m\xE9moire de la console Wii a \xE9t\xE9 \n"
    "endommag\xE9""e. Veuillez vous r\xE9""f\xE9rer au\n"
    "Mode d'emploi de la Wii pour plus de\n"
    "d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nLa memoria de la consola Wii\n"
    "est\xE1 da\xF1""ada. Consulta el manual de\n"
    "operaciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nLa memoria della console Wii e\n"
    "danneggiata. Per maggiori informazioni,\n"
    "consulta il manuale di istruzioni della\n"
    "console Wii.",

    // SC_LANG_NL
    "\n\n\nHet interne geheugen van het\n"
    "Wii-systeem is beschadigd. Lees de\n"
    "Wii-handleiding voor meer informatie.",
};

// IPC_RESULT_CORRUPT (Europe)
static const char* const sUnk80764A1C[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリが壊れました。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nThe Wii System Memory has been damaged.\n"
    "Please refer to the Wii Operations Manual\n"
    "for details.",

    // SC_LANG_DE
    "\n\n\nDer Speicher der Wii-Konsole\n"
    "ist beschadigt. Bitte lies die\n"
    "Wii-Bedienungsanleitung, um weitere\n"
    "Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nLa m\xE9moire de la console Wii est\n"
    "endommag\xE9""e. Veuillez vous r\xE9""f\xE9rer au\n"
    "mode d'emploi Wii pour plus de d\xE9tails.\n",

    // SC_LANG_SP
    "\n\n\nLa memoria de la consola Wii est\xE1 da\xF1""ada.\n"
    "Consulta el manual de instrucciones de la\n"
    "consola Wii para obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nLa memoria della console Wii e\n"
    "danneggiata. Per maggiori informazioni,\n"
    "consulta il manuale di istruzioni della\n"
    "console Wii.",

    // SC_LANG_NL
    "\n\n\nHet interne geheugen van het\n"
    "Wii-systeem is beschadigd. Lees de\n"
    "Wii-handleiding voor meer informatie.",
};

// IPC_RESULT_CORRUPT (China, Korea)
static const char* const sUnk80888818[] = {
    // SC_LANG_JP
    "\n\nエラーコード４０８。\n"
    "\nWii本体保存メモリが壊れました。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\nError #408,\n"
    "\nThe Wii system memory has been damaged.\n"
    "Refer to the Wii Operations Manual for\n"
    "details.",
};

// IPC_RESULT_BUSY, IPC_RESULT_ALLOC_FAILED
static const char* const sUnk80764A38[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの書き込み/読み出しが\n"
    "できませんでした。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nCould not access Wii system memory.\n"
    "Refer to the Wii Operations Manual for\n"
    "details.",

    // SC_LANG_DE
    "\n\n\nAuf den Speicher der Wii-Konsole konnte\n"
    "nicht zugegriffen werden. Bitte lies die\n"
    "Wii-Bedienungsanleitung, um weitere\n"
    "Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nImpossible d'acc\xE9""der \xE0 la m\xE9moire de\n"
    "la console Wii. Veuillez vous r\xE9""f\xE9rer\n"
    "au Mode d'emploi de la Wii pour plus\n"
    "de d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nNo se ha podido acceder a la memoria de\n"
    "la consola Wii. Consulta el manual de\n"
    "operaciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nImpossibile accedere alla memoria della\n"
    "console Wii. Per maggiori informazioni,\n"
    "consulta il manuale di istruzioni della\n"
    "console Wii.",

    // SC_LANG_NL
    "\n\n\nHet interne geheugen van het Wii-systeem\n"
    "kan niet worden gelezen of beschreven.\n"
    "Lees de Wii-handleiding voor meer\n"
    "informatie.",
};

// IPC_RESULT_BUSY, IPC_RESULT_ALLOC_FAILED (Europe)
static const char* const sUnk80764A54[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの書き込み/読み出しが\n"
    "できませんでした。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nCould not access the Wii System Memory.Please refer to the Wii Operations Manual\n"
    "for details.",

    // SC_LANG_DE
    "\n\n\nAuf den Speicher der Wii-Konsole konnte\n"
    "nicht zugegriffen werden. Bitte lies die\n"
    "Wii-Bedienungsanleitung, um weitere\n"
    "Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nImpossible d'acc\xE9""der \xE0 la m\xE9moire de la\n"
    "console Wii. Veuillez vous r\xE9""f\xE9rer au\n"
    "mode d'emploi Wii pour plus de d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nNo se ha podido acceder a la memoria de\n"
    "la consola Wii. Consulta el manual de\n"
    "instrucciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nImpossibile accedere alla memoria della\n"
    "console Wii. Per maggiori informazioni,\n"
    "consulta il manuale di istruzioni della\n"
    "console Wii.",

    // SC_LANG_NL
    "\n\n\nHet interne geheugen van het Wii-systeem\n"
    "kan niet worden gelezen of beschreven.\n"
    "Lees de Wii-handleiding voor meer\n"
    "informatie.",
};

// IPC_RESULT_BUSY, IPC_RESULT_ALLOC_FAILED (China, Korea)
static const char* const sUnk80888820[] = {
    // SC_LANG_JP
    "\n\nエラーコード４１１。\n"
    "\nWii本体保存メモリの書き込み/読み出しが\n"
    "できませんでした。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\nError #411,\n"
    "\nCould not access Wii system memory.\n"
    "Refer to the Wii Operations Manual for\n"
    "details.",
};

// -117, -9
static const char* const sUnk80764A70[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの書き込み/読み出し中に\n"
    "エラーが発生しました。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nAn error occurred while accessing Wii\n"
    "system memory. Refer to the Wii\n"
    "Operations Manual for details.",

    // SC_LANG_DE
    "\n\n\nBeim Zugriff auf den Speicher der\n"
    "Wii-Konsole ist ein Fehler aufgetreten.\n"
    "Bitte lies die Wii-Bedienungsanleitung,\n"
    "um weitere Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nUne erreur est survenue pendant le\n"
    "processus de lecture ou d'\xE9""criture\n"
    "dans la m\xE9moire de la console Wii.\n"
    "Veuillez vous r\xE9""f\xE9rer au Mode d'emploi\n"
    "de la Wii pour plus de d\xE9tails.",

    // SC_LANG_SP
    "\n\n\nSe ha producido un error al intentar\n"
    "acceder a la memoria de la consola Wii.\n"
    "Consulta el manual de operaciones\n"
    "de la consola Wii para obtener m\xE1s\n"
    "informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nSi \xE8 verificato un errore durante la\n"
    "lettura o la modifica dei dati\n"
    "all'interno della memoria della\n"
    "console Wii. Per maggiori informazioni,\n"
    "consulta il manuale di istruzioni della\n"
    "console Wii.",

    // SC_LANG_NL
    "\n\n\nEr is een fout opgetreden tijdens het\n"
    "lezen of beschrijven van het interne\n"
    "geheugen van het Wii-systeem. Lees de\n"
    "Wii-handleiding voor meer informatie.",
};

// -117, -9 (Europe)
static const char* const sUnk80764A8C[] = {
    // SC_LANG_JP
    "\n\n\nWii本体保存メモリの書き込み/読み出し中に\n"
    "エラーが発生しました。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\n\nAn error occurred during the process of\n"
    "reading from or writing to the Wii System\n"
    "Memory. Please refer to the Wii Operations\n"
    "Manual for details.",

    // SC_LANG_DE
    "\n\n\nBeim Zugriff auf den Speicher der\n"
    "Wii-Konsole ist ein Fehler aufgetreten.\n"
    "Bitte lies die Wii-Bedienungsanleitung,\n"
    "um weitere Informationen zu erhalten.",

    // SC_LANG_FR
    "\n\n\nUne erreur est survenue avec la m\xE9moire\n"
    "de la console Wii pendant le processus\n"
    "de lecture ou d'\xE9""criture. Veuillez vous\n"
    "r\xE9""f\xE9rer au mode d'emploi Wii pour plus\n"
    "de d\xE8tails.",

    // SC_LANG_SP
    "\n\n\nSe ha producido un error durante la\n"
    "lectura o escritura de la memoria de\n"
    "la consola Wii. Consulta el manual de\n"
    "instrucciones de la consola Wii para\n"
    "obtener m\xE1s informaci\xF3n.",

    // SC_LANG_IT
    "\n\n\nSi \xE8 verificato un errore durante la\n"
    "lettura o la modifica dei dati\n"
    "all'interno della memoria della\n"
    "console Wii. Per maggiori informazioni,\n"
    "consulta il manuale di istruzioni della\n"
    "console Wii.",

    // SC_LANG_NL
    "\n\n\nEr is een fout opgetreden tijdens het\n"
    "lezen of beschrijven van het interne\n"
    "geheugen van het Wii-systeem. Lees de\n"
    "Wii-handleiding voor meer informatie.",
};

// -117, -9 (China, Korea)
static const char* const sUnk80888828[] = {
    // SC_LANG_JP
    "\n\nエラーコード４１２。\n"
    "\nWii本体保存メモリの書き込み/読み出し中に\n"
    "エラーが発生しました。\n"
    "くわしくはWii本体の取扱説明書をお読み\n"
    "ください。",

    // SC_LANG_EN
    "\n\nError #412,\n"
    "\nAn error occurred while accessing Wii\n"
    "system memory. Refer to the Wii\n"
    "Operations Manual for details.",
};

// clang-format on

static const char* const* nandGetErrorMessages(s32 error, s32 region) {
    u8 i = 0;
    const NANDErrorMessage messages[] = {
        {IPC_RESULT_MAXBLOCKS, NAND_MESSAGE_DEFAULT, sUnk80764990},
        {IPC_RESULT_MAXFILES, NAND_MESSAGE_DEFAULT, sUnk807649C8},
        {IPC_RESULT_CORRUPT, NAND_MESSAGE_DEFAULT, sUnk80764A00},
        {IPC_RESULT_BUSY, NAND_MESSAGE_DEFAULT, sUnk80764A38},
        {IPC_RESULT_ALLOC_FAILED, NAND_MESSAGE_DEFAULT, sUnk80764A38},
        {-117, NAND_MESSAGE_DEFAULT, sUnk80764A70},
        {-9, NAND_MESSAGE_DEFAULT, sUnk80764A70},
        {IPC_RESULT_MAXBLOCKS, NAND_MESSAGE_EUROPE, sUnk807649AC},
        {IPC_RESULT_MAXFILES, NAND_MESSAGE_EUROPE, sUnk807649E4},
        {IPC_RESULT_CORRUPT, NAND_MESSAGE_EUROPE, sUnk80764A1C},
        {IPC_RESULT_BUSY, NAND_MESSAGE_EUROPE, sUnk80764A54},
        {IPC_RESULT_ALLOC_FAILED, NAND_MESSAGE_EUROPE, sUnk80764A54},
        {-117, NAND_MESSAGE_EUROPE, sUnk80764A8C},
        {-9, NAND_MESSAGE_EUROPE, sUnk80764A8C},
        {IPC_RESULT_MAXBLOCKS, NAND_MESSAGE_CHINA_KOREA, sUnk80888808},
        {IPC_RESULT_MAXFILES, NAND_MESSAGE_CHINA_KOREA, sUnk80888810},
        {IPC_RESULT_CORRUPT, NAND_MESSAGE_CHINA_KOREA, sUnk80888818},
        {IPC_RESULT_BUSY, NAND_MESSAGE_CHINA_KOREA, sUnk80888820},
        {IPC_RESULT_ALLOC_FAILED, NAND_MESSAGE_CHINA_KOREA, sUnk80888820},
        {-117, NAND_MESSAGE_CHINA_KOREA, sUnk80888828},
        {-9, NAND_MESSAGE_CHINA_KOREA, sUnk80888828},
    };

    while (i < ARRAY_SIZE(messages)) {
        if (messages[i].region == region) {
            if (error == messages[i].error) {
                return messages[i].messages;
            }
            i++;
        } else {
            i += NAND_MESSAGE_ERROR_MAX;
        }
    }

    return sUnk80764A70;
}

static void __NANDShowErrorMessage(s32 error) {
    const char* const* messages;
    const char* message;
    const GXColor bgColor = {0, 0, 0, 0};
    const GXColor textColor = {255, 255, 255, 0};

    if (SCGetLanguage() == SC_LANG_JP) {
        OSSetFontEncode(OS_FONT_ENCODE_SJIS);
    } else {
        OSSetFontEncode(OS_FONT_ENCODE_ANSI);
    }

    switch (SCGetProductGameRegion()) {
    default:
        messages = nandGetErrorMessages(error, NAND_MESSAGE_DEFAULT);
        break;
    case SC_REGION_EU:
        messages = nandGetErrorMessages(error, NAND_MESSAGE_EUROPE);
        break;
    case SC_REGION_KR:
    case SC_REGION_CN:
        messages = nandGetErrorMessages(error, NAND_MESSAGE_CHINA_KOREA);
        break;
    }

    message = (SCGetLanguage() > SC_LANG_NL) ? messages[SC_LANG_EN]
                                             : messages[SCGetLanguage()];

    OSFatal(textColor, bgColor, message);
}

BOOL NANDSetAutoErrorMessaging(BOOL enabled) {
    BOOL level;
    BOOL old;

    level = OSDisableInterrupts();

    old = (NANDErrorFunc != NULL);

    if (enabled) {
        NANDErrorFunc = __NANDShowErrorMessage;
    } else {
        NANDErrorFunc = NULL;
    }

    OSRestoreInterrupts(level);
    return old;
}

void __NANDPrintErrorMessage(s32 result) {
    if (NANDErrorFunc != NULL) {
        NANDErrorFunc(result);
    }
}
