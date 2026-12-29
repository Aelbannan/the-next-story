#include "ErrorManager.h"

#include <stdio.h>
#include <string.h>

#include "GameTask.h"
#include "HomeButtonMenu.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MemoryTag.h"
#include "atn/AudioDevice.h"
#include "atn/Color.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/FadeColor.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/NandManager.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SequenceControl.h"
#include "atn/SoundHandle.h"
#include "atn/SoundManager.h"
#include "atn/VideoTHP.h"
#include "atn/WiiPad.h"
#include "main.h"
#include "tns/widescreen.hpp"

#include <revolution/GX.h>
#include <revolution/MTX.h>
#include <revolution/dvd/dvd.h>
#include <revolution/dvd/dvdfatal.h>

// Sizes of the font of the console with its header. Missing in OSFont.h of libs/.
#define OS_FONT_SIZE_ANSI (288 + 131072)
#define OS_FONT_SIZE_SJIS (3840 + 1179648)

ErrorManager* ErrorManager::instance_;

// Converts a message for the current language, returns the number of characters. The text of the other languages is
// Windows-1252 and not UTF-8.
unsigned int ConvertMessage(wchar_t* dest, const char* text, unsigned long size) {  // 0x80363C28, name descriptive
    if (atn::GetLangType() == 0) {
        return atn::Font::instance_->ConvertUnicode(dest, text, size);
    }
    if (dest == 0 || text == 0) {
        return 0;
    }
    unsigned int count = 0;
    unsigned int length = strlen(text);
    for (unsigned int i = 0; i < length; i++) {
        dest[count++] = (unsigned char)*text;
        if (count >= size - 1) {
            break;
        }
        text++;
    }
    dest[count] = 0;
    return count + 1;
}

// Lines of the messages, by language and Error. The octal numbers are Windows-1252.
// 0x8074CCD0, name descriptive: texts by language, error and line
static const char* const sErrorTexts[6][ErrorManager::ERROR_NUM][4] = {
    // Japanese
    {
        {"", "", "", ""},
        {"", "", "", ""},
        {"ラストストーリーのディスクを", "セットしてください。", "", ""},
        {"ラストストーリーのディスクを", "セットしてください。", "", ""},
        {"ディスクを読めませんでした。", "くわしくはWii本体の取扱説明書を", "お読みください。", ""},
        {"Wiiリモコンの通信が切れました。", "", "", ""},
        {"Wiiリモコンにヌンチャクまたは", "クラシックコントローラを", "接続してください。", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Wii本体保存メモリの書き込み/読み出しができませんでした。", "くわしくはWii本体の取扱説明書をお読みください。", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"データが壊れているため、セーブデータを使用できません。", "セーブデータを作り直しますか？", "$Baはい", "$Bmbいいえ"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"データが壊れているため、セーブデータを使用できません。", "セーブデータを作り直しますか？", "$Baはい", "$Bmbいいえ"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Wii本体保存メモリの空き容量が不足しています。",
         "Wiiメニューのデータ管理画面でデータをSDカードに移動するか",
         "データを消去して11ブロックの空きブロックを用意してください。",
         ""},
        {"Wii本体保存メモリの空きファイル数が不足しています。", "Wiiメニューのデータ管理画面でデータをSDカードに移動するか", "データを消去してください。", ""},
        {"Wii本体保存メモリの空き容量が不足しています。",
         "Wiiメニューのデータ管理画面でデータをSDカードに移動するか",
         "データを消去して11ブロックの空きブロックを用意してください。",
         ""},
        {"Wii本体保存メモリの空きファイル数が不足しています。", "Wiiメニューのデータ管理画面でデータをSDカードに移動するか", "データを消去してください。", ""},
        {"", "", "", ""},
        {"Wiiメニューのデータ管理画面を開きますか？", "", "$Baはい", "$Bmbいいえ"},
    },
    // English
    {
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "Please insert The Last Story disc.", "", ""},
        {"", "Please insert The Last Story disc.", "", ""},
        {"The disc could not be read.", "Refer to the Wii Operations", "Manual for details.", ""},
        {"", "Communications with the Wii Remote have been interrupted.", "", ""},
        {"Connect a Nunchuk or", "Classic Controller to", "the Wii Remote.", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Could not access the Wii System Memory.",
         "Refer to the Wii Operations Manual for details.",
         "",
         ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"The save data cannot be used because the data is corrupted.",
         "Recreate save data?",
         "$BaYes",
         "$BmbNo"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"The save data cannot be used because the data is corrupted.",
         "Recreate save data?",
         "$BaYes",
         "$BmbNo"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"There is not enough available space in the Wii System Memory.",
         "Create 11 blocks of free space either by moving data to an SD Card",
         "or deleting data in the Wii console's Data Management screen.",
         ""},
        {"There is not enough available space in the Wii System Memory.",
         "Either move data to an SD Card or delete data in",
         "the Wii console's Data Management screen.",
         ""},
        {"There is not enough available space in the Wii System Memory.",
         "Create 11 blocks of free space either by moving data to an SD Card",
         "or deleting data in the Wii console's Data Management screen.",
         ""},
        {"There is not enough available space in the Wii System Memory.",
         "Either move data to an SD Card or delete data in",
         "the Wii console's Data Management screen.",
         ""},
        {"", "", "", ""},
        {"Return to the Wii Menu Data Management screen?", "", "$BaYes", "$BmbNo"},
    },
    // German
    {
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "Bitte schiebe die The Last Story-Disc ein.", "", ""},
        {"", "Bitte schiebe die The Last Story-Disc ein.", "", ""},
        {"Diese Disc kann nicht gelesen werden.",
         "Bitte lies die Wii-Bedienungsanleitung,",
         "um weitere Informationen zu erhalten.",
         ""},
        {"", "Die Verbindung zur Wii-Fernbedienung wurde unterbrochen.", "", ""},
        {"Bitte ein Nunchuk oder einen Classic Controller",
         "an die Wii-Fernbedienung anschlie\337en.",
         "",
         ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Auf den Speicher der Wii-Konsole konnte nicht zugegriffen",
         "werden. Bitte lies die Wii-Bedienungsanleitung, um weitere",
         "Informationen zu erhalten.",
         ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Die Datei ist fehlerhaft und kann daher nicht verwendet werden.",
         "Speicherdaten wiederherstellen?",
         "$BaJa",
         "$BmbNein"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Die Datei ist fehlerhaft und kann daher nicht verwendet werden.",
         "Speicherdaten wiederherstellen?",
         "$BaJa",
         "$BmbNein"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Nicht gen\374gend freier Platz im Speicher der Wii-Konsole vorhanden.",
         "Bitte rufe den Datenverwaltungsbildschirm der Wii-Konsole auf, um",
         "Daten auf eine SD Card zu verschieben oder zu l\366schen",
         "(erforderliche Bl\366cke: 11)."},
        {"Nicht gen\374gend freier Platz im Speicher der Wii-Konsole vorhanden.",
         "Bitte rufe den Datenverwaltungsbildschirm der Wii-Konsole auf, um",
         "Daten auf eine SD Card zu verschieben oder zu l\366schen.",
         ""},
        {"Nicht gen\374gend freier Platz im Speicher der Wii-Konsole vorhanden.",
         "Bitte rufe den Datenverwaltungsbildschirm der Wii-Konsole auf, um",
         "Daten auf eine SD Card zu verschieben oder zu l\366schen",
         "(erforderliche Bl\366cke: 11)."},
        {"Nicht gen\374gend freier Platz im Speicher der Wii-Konsole vorhanden.",
         "Bitte rufe den Datenverwaltungsbildschirm der Wii-Konsole auf, um",
         "Daten auf eine SD Card zu verschieben oder zu l\366schen.",
         ""},
        {"", "", "", ""},
        {"Zum Datenverwaltungsbildschirm?", "", "$BaJa", "$BmbNein"},
    },
    // French
    {
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "Veuillez ins\351rer le disque The Last Story.", "", ""},
        {"", "Veuillez ins\351rer le disque The Last Story.", "", ""},
        {"Impossible de lire le disque.",
         "Veuillez vous r\351f\351rer au mode",
         "d'emploi Wii pour plus de d\351tails.",
         ""},
        {"", "La connexion avec la t\351l\351commande Wii a \351t\351 interrompue.", "", ""},
        {"Veuillez connecter un Nunchuk ou ",
         "une manette classique \340 la t\351l\351commande Wii.",
         "",
         ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Impossible d'acc\351der \340 la m\351moire de la console Wii. ",
         "Veuillez vous r\351f\351rer au mode d'emploi Wii pour plus de d\351tails.",
         "",
         ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Ces donn\351es de sauvegarde ne peuvent pas \352tre utilis\351es car ",
         "le fichier est corrompu. Cr\351er de nouvelles donn\351es de sauvegarde ?",
         "$BaOui",
         "$BmbNon"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Ces donn\351es de sauvegarde ne peuvent pas \352tre utilis\351es car ",
         "le fichier est corrompu. Cr\351er de nouvelles donn\351es de sauvegarde ?",
         "$BaOui",
         "$BmbNon"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Il n'y a pas assez d'espace libre dans la m\351moire de la console Wii. ",
         "Lib\351rez 11 blocs en transf\351rant des donn\351es vers une carte SD ou ",
         "en les effa\347ant depuis l'\351cran de gestion des donn\351es de la console Wii.",
         ""},
        {"Il n'y a pas assez d'espace libre dans la m\351moire de la console Wii.",
         "Transf\351rez des donn\351es sur une carte SD ou effacez des donn\351es ",
         "inutiles depuis l'\351cran de gestion des donn\351es de la console Wii.",
         ""},
        {"Il n'y a pas assez d'espace libre dans la m\351moire de la console Wii. ",
         "Lib\351rez 11 blocs en transf\351rant des donn\351es vers une carte SD ou ",
         "en les effa\347ant depuis l'\351cran de gestion des donn\351es de la console Wii.",
         ""},
        {"Il n'y a pas assez d'espace libre dans la m\351moire de la console Wii.",
         "Transf\351rez des donn\351es sur une carte SD ou effacez des donn\351es ",
         "inutiles depuis l'\351cran de gestion des donn\351es de la console Wii.",
         ""},
        {"", "", "", ""},
        {"Retourner \340 l'\351cran de gestion des donn\351es du menu Wii ?",
         "",
         "$BaOui",
         "$BmbNon"},
    },
    // Spanish
    {
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "Inserta el disco de The Last Story.", "", ""},
        {"", "Inserta el disco de The Last Story.", "", ""},
        {"No se puede leer el disco. Consulta el",
         "manual de instrucciones de la consola Wii",
         "para obtener m\341s informaci\363n.",
         ""},
        {"", "Se ha interrumpido la conexi\363n con el mando de Wii.", "", ""},
        {"", "Conecta un Nunchuk o un mando cl\341sico al mando de Wii.", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"No se ha podido acceder a la memoria de la consola Wii.",
         "Consulta el manual de instrucciones de la consola Wii",
         "para obtener m\341s informaci\363n.",
         ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Los datos est\341n da\361ados y no se pueden usar.",
         "\277Quieres crear datos de guardado nuevos?",
         "$BaS\355",
         "$BmbNo"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Los datos est\341n da\361ados y no se pueden usar.",
         "\277Quieres crear datos de guardado nuevos?",
         "$BaS\355",
         "$BmbNo"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"No hay suficiente espacio libre en la memoria de la consola Wii.",
         "Bloques libres necesarios: 11. Transfiere datos a una tarjeta SD o borra",
         "los que no necesites en la pantalla de gesti\363n de datos de la consola Wii.",
         ""},
        {"No hay suficiente espacio libre en la memoria de la consola Wii.",
         "Transfiere datos a una tarjeta SD o borra los que no necesites",
         "en la pantalla de gesti\363n de datos de la consola Wii.",
         ""},
        {"No hay suficiente espacio libre en la memoria de la consola Wii.",
         "Bloques libres necesarios: 11. Transfiere datos a una tarjeta SD o borra",
         "los que no necesites en la pantalla de gesti\363n de datos de la consola Wii.",
         ""},
        {"No hay suficiente espacio libre en la memoria de la consola Wii.",
         "Transfiere datos a una tarjeta SD o borra los que no necesites",
         "en la pantalla de gesti\363n de datos de la consola Wii.",
         ""},
        {"", "", "", ""},
        {"\277Ir a la pantalla de gesti\363n de datos del men\372 de Wii?",
         "",
         "$BaS\355",
         "$BmbNo"},
    },
    // Italian
    {
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "Inserisci il disco di The Last Story.", "", ""},
        {"", "Inserisci il disco di The Last Story.", "", ""},
        {"Impossibile leggere il disco. Per",
         "maggiori informazioni, consulta il",
         "manuale di istruzioni della console Wii.",
         ""},
        {"", "Il collegamento con il telecomando Wii si \350 interrotto.", "", ""},
        {"Collega un Nunchuk o un controller", "tradizionale al telecomando Wii.", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Impossibile accedere alla memoria della console Wii.",
         "Per maggiori informazioni, consulta il manuale",
         "di istruzioni della console Wii.",
         ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Il file di salvataggio non pu\362 essere usato perch\351 i dati",
         "sono danneggiati. Ricreare i dati di salvataggio?",
         "$BaS\354",
         "$BmbNo"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Il file di salvataggio non pu\362 essere usato perch\351 i dati",
         "sono danneggiati. Ricreare i dati di salvataggio?",
         "$BaS\354",
         "$BmbNo"},
        {"", "", "", ""},
        {"", "", "", ""},
        {"", "", "", ""},
        {"Non c'\350 abbastanza spazio libero nella memoria della console Wii.",
         "Blocchi liberi necessari: 11. Per creare spazio, vai allo schermo",
         "Gestione dati della console Wii e cancella alcuni dati o trasferiscili",
         "in una scheda SD."},
        {"Non c'\350 abbastanza spazio libero nella memoria della console Wii.",
         "Per creare spazio, vai allo schermo Gestione dati della console Wii",
         "e cancella alcuni dati o trasferiscili in una scheda SD.",
         ""},
        {"Non c'\350 abbastanza spazio libero nella memoria della console Wii.",
         "Blocchi liberi necessari: 11. Per creare spazio, vai allo schermo",
         "Gestione dati della console Wii e cancella alcuni dati o trasferiscili",
         "in una scheda SD."},
        {"Non c'\350 abbastanza spazio libero nella memoria della console Wii.",
         "Per creare spazio, vai allo schermo Gestione dati della console Wii",
         "e cancella alcuni dati o trasferiscili in una scheda SD.",
         ""},
        {"", "", "", ""},
        {"Vuoi andare allo schermo Gestione dati del menu Wii?", "", "$BaS\354", "$BmbNo"},
    },
};

// Variables of the layouts for the lines.
// 0x80789EB0, name descriptive: variables of the layout for the lines
static const char* sErrorTextVars[] = {"select00_text", "select01_text", "select02_text", "string0007(1)"};
static const char* sChoiceTextVars[] = {"select00_text", "select01_text"};  // 0x80789EC0, name descriptive

void ErrorManager::CreateInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) ErrorManager;
    }
}

ErrorManager::ErrorManager()
    : mError(ERROR_NONE),
      mLastError(ERROR_NONE),
      mWaitFrame(0),
      mCheckPad(0),
      mExtensionWaitFrame(0),
      mPauseFlags(0),
      mIsLoading(0),
      mIsLayoutLocked(0),
      mIsStopped(0),
      mErrorLayout(0),
      mSaveErrorLayout(0),
      mChoiceLayout(0),
      mCursorLayout(0),
      mIsLayoutReady(0),
      mIsErrorClosing(0),
      mIsSaveErrorClosing(0),
      mChoice(0),
      mFade(0) {
    DVDSetAutoFatalMessaging(TRUE);
}

void ErrorManager::Update() {
    if (mIsStopped) {
        return;
    }
    if (mErrorLayout == 0) {
        if (!mIsLayoutLocked) {
            mErrorLayout = atn::D2A_Task::SetTask(gRootTask, "/data/d2anime/camp_info4.d2a", 0);
            mErrorLayout->SetTaskPause(1);
            mErrorLayout->SetLayer(atn::RenderManager::LAYER_DEBUG);
            mSaveErrorLayout = atn::D2A_Task::SetTask(gRootTask, "/data/d2anime/camp_info4.d2a", 0);
            mSaveErrorLayout->SetTaskPause(1);
            mChoiceLayout = atn::D2A_Task::SetTask(gRootTask, "/data/d2anime/camp_info7.d2a", 0);
            mChoiceLayout->SetTaskPause(1);
            mCursorLayout = atn::D2A_Task::SetTask(gRootTask, "/data/d2anime/camp_cursor.d2a", 0);
            mCursorLayout->SetTaskPause(1);
        }
    } else if (!mIsLayoutReady) {
        if (mErrorLayout->IsQueriedTask() && mSaveErrorLayout->IsQueriedTask() && mChoiceLayout->IsQueriedTask()) {
            mErrorLayout->SetTaskPause(0);
            mErrorLayout->FreezeTask();
            mErrorLayout->SetLoop(0);
            mErrorLayout->mData.mVars.SetVariablePos("pos0001(1)", -15000.0f, 4);
            mSaveErrorLayout->SetTaskPause(0);
            mSaveErrorLayout->FreezeTask();
            mSaveErrorLayout->SetLoop(0);
            mChoiceLayout->SetTaskPause(0);
            mChoiceLayout->FreezeTask();
            mChoiceLayout->SetLoop(0);
            mCursorLayout->SetTaskPause(0);
            mCursorLayout->FreezeTask();
            mCursorLayout->SetLoop(1);
            mIsLayoutReady = 1;
        }
    }
    if (mFade == 0 && gRootTask != 0) {
        mFade = atn::FadeColor::SetTask(gRootTask, 1, 0, 0xFF000000);
        mFade->mDepth = -10000.0f;
    }

    if (mError == ERROR_NONE && mLastError != ERROR_NONE) {
        mLastError = ERROR_NONE;
    }

    int error = ERROR_NONE;
    if (!IsLoading()) {
        if (mCheckPad) {
            atn::WiiPad* pad = atn::WiiPad::instance_;
            if (pad != 0 && !(HomeButtonMenu::instance_ != 0 && HomeButtonMenu::instance_->IsOpen())) {
                if (!atn::WiiPad::instance_->IsConnected(0)) {
                    error = ERROR_PAD_DISCONNECTED;
                }
                int type = pad->mStatus[0][0].dev_type;
                if (mError != ERROR_PAD_DISCONNECTED && error == ERROR_NONE && mExtensionWaitFrame <= 0 &&
                    type != WPAD_DEV_FREESTYLE && type != WPAD_DEV_CLASSIC) {
                    error = ERROR_PAD_NO_EXTENSION;
                }
            }
        }
        if (mExtensionWaitFrame > 0) {
            mExtensionWaitFrame--;
        }
    }
    switch (DVDGetDriveStatus()) {
    case DVD_STATE_FATAL:
        error = ERROR_DVD_FATAL;
        break;
    case DVD_STATE_NO_DISK:
        error = ERROR_DVD_NO_DISK;
        break;
    case DVD_STATE_WRONG_DISK_ID:
        error = ERROR_DVD_WRONG_DISK;
        break;
    case DVD_STATE_DISK_ERROR:
        error = ERROR_DVD_RETRY;
        break;
    }
    // A message of the drive stays while __DVDGetDriveStatus() is 0,
    // one of the Wii Remote while the home button menu is open.
    if (error == ERROR_NONE) {
        if (mError >= ERROR_DVD_FATAL && mError <= ERROR_DVD_RETRY && __DVDGetDriveStatus() == 0) {
            error = mError;
        }
        if (GetError() >= ERROR_PAD_DISCONNECTED && GetError() <= ERROR_PAD_NO_EXTENSION &&
            HomeButtonMenu::instance_ != 0 && HomeButtonMenu::instance_->IsOpen()) {
            error = mError;
        }
    }

    if (error == ERROR_NONE) {
        if (mWaitFrame > 0) {
            mWaitFrame--;
        } else if (mError != ERROR_NONE) {
            if (mError == ERROR_PAD_DISCONNECTED) {
                mExtensionWaitFrame = 15;
            }
            mLastError = mError;
            mError = error;
            if (mIsLayoutReady && !mErrorLayout->IsFreezeTask()) {
                mErrorLayout->SetTimerStep(-1.0f);
                mIsErrorClosing = 1;
            }
            if (mFade != 0 && mFade->mActive) {
                mFade->SetHold(0);
                mFade->mStep = -1;
                mFade->mTime = mFade->mDuration + mFade->mStart + mFade->mHold;
                mFade->mActive = 1;
            }
            mFont.reset();
        }
    } else if (mError != error) {
        mError = error;
        mWaitFrame = 3;
        if (!IsLoading()) {
            mIsErrorClosing = 0;
            for (int i = 0; i < 4; i++) {
                wchar_t text[0x100];
                ConvertMessage(text, sErrorTexts[atn::GetLangType()][mError][i], 0x100);
                mErrorLayout->mData.mVars.SetVariableString(sErrorTextVars[i], text);
            }
            mErrorLayout->SetTimerStep(1.0f);
            mErrorLayout->MeltTask();
        } else {
            if (mFade != 0) {
                mFade->SetHold(30000);
                mFade->mStep = 1;
                mFade->mTime = 0;
                mFade->mActive = 1;
            }
            LoadSystemFont();
        }
        if (mError >= ERROR_DVD_FATAL && mError <= ERROR_DVD_RETRY && MP::Manager2::instance_ != 0) {
            MP::Manager2::instance_->OnDvdError();
        }
    }

    if (mIsErrorClosing && !mErrorLayout->IsFreezeTask() && mErrorLayout->GetTimer() <= 0.0f) {
        mErrorLayout->FreezeTask();
        mIsErrorClosing = 0;
    }
    if (mIsSaveErrorClosing) {
        if (!mSaveErrorLayout->IsFreezeTask() && mSaveErrorLayout->GetTimer() <= 0.0f) {
            mSaveErrorLayout->FreezeTask();
            mIsSaveErrorClosing = 0;
        }
        if (!mChoiceLayout->IsFreezeTask() && mChoiceLayout->GetTimer() <= 0.0f) {
            mChoiceLayout->FreezeTask();
            mIsSaveErrorClosing = 0;
        }
    }
    if (mFade != 0 && mFade->mActive && mFade->mStep > 0.0f && mFade->mTime >= mFade->mDuration) {
        mFade->mStep = 0;
    }

    if (mError == ERROR_NONE) {
        if (mPauseFlags) {
            if (atn::SequenceControl::m_pSequenceControl != 0 && (mPauseFlags & PAUSE_GAME) == PAUSE_GAME) {
                atn::SequenceControl::m_pSequenceControl->SetTaskPause(0);
            }
            if (atn::SoundManager::instance_ != 0 && (mPauseFlags & PAUSE_SOUNDS) == PAUSE_SOUNDS) {
                atn::SoundManager::instance_->SetPauseAll(0, atn::SoundManager::PAUSE_ERROR, 9);
            }
            if (atn::AudioDevice::instance_ != 0 && (mPauseFlags & PAUSE_REVERB) == PAUSE_REVERB) {
                atn::AudioDevice::instance_->SetPauseSoundFx(0, 8, 0);
            }
            if (gVideoTHP != 0 && gVideoTHP->GetState() == atn::Video::STATE_PAUSE &&
                (mPauseFlags & PAUSE_MOVIE) == PAUSE_MOVIE) {
                gVideoTHP->Resume();
            }
            if (GameTask::instance_ != 0) {
                GameTask::instance_->ClearEventTime();
            }
            mPauseFlags = 0;
        }
    } else {
        int canPause = 1;
        if (MP::Manager2::instance_ != 0 && gNetManager->IsConnected()) {
            canPause = 0;
        }
        if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsBusy()) {
            canPause = 0;
        }
        if (canPause && !mPauseFlags) {
            if (atn::SequenceControl::m_pSequenceControl != 0 &&
                !atn::SequenceControl::m_pSequenceControl->IsPausedTask()) {
                atn::SequenceControl::m_pSequenceControl->SetTaskPause(1);
                mPauseFlags |= PAUSE_GAME;
            }
            if (atn::SoundManager::instance_ != 0) {
                atn::SoundManager::instance_->SetPauseAll(1, atn::SoundManager::PAUSE_ERROR, 0);
                mPauseFlags |= PAUSE_SOUNDS;
            }
            if (atn::AudioDevice::instance_ != 0) {
                atn::AudioDevice::instance_->SetPauseSoundFx(1, 8, 0);
                mPauseFlags |= PAUSE_REVERB;
            }
            if (gVideoTHP != 0 && gVideoTHP->GetState() == atn::Video::STATE_PLAY) {
                gVideoTHP->Pause();
                mPauseFlags |= PAUSE_MOVIE;
            }
        }
    }
}

void ErrorManager::LoadFontTexture(void* texture) {
    GXTexObj object;
    GXInitTexObj(&object, texture, mFont->sheetWidth, mFont->sheetHeight, (GXTexFmt)mFont->sheetFormat, GX_CLAMP,
                 GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&object, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&object, GX_TEXMAP0);
    Mtx matrix;
    PSMTXScale(matrix, 1.0f / mFont->sheetWidth, 1.0f / mFont->sheetHeight, 1.0f);
    GXLoadTexMtxImm(matrix, GX_TEXMTX0, GX_MTX_2x4);
    GXSetNumTexGens(1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0);
}

void ErrorManager::DrawString(int x, int y, const char* message) {
    char buffer[0x100];
    int offset = 0;
    sprintf(buffer, "%s\0", message);  // the string pool of the game has a second 0 here (0x8074D927)
    const char* text = buffer;
    while (*text != 0) {
        void* texture;
        u32 u;
        u32 v;
        u32 width;
        text = OSGetFontTexture(text, &texture, &u, &v, &width);
        LoadFontTexture(texture);
        DrawChar(x + offset, y, u, v);
        offset += width;
    }
}

void ErrorManager::Draw() {
    if (!IsLoading()) {
        if (mError != ERROR_NONE && (!mIsLayoutReady || mErrorLayout == 0 || mErrorLayout->IsFreezeTask())) {
            float size = 20.0f;
            for (unsigned int i = 0; i < 4; i++) {
                wchar_t text[0x100];
                ConvertMessage(text, sErrorTexts[atn::GetLangType()][mError][i], 0x100);
                atn::DrawHelper::instance_->DrawFontU(80.0f, 80.0f + 1.1f * size * i, -100000.0f, size, size, text,
                                                      0xFFFFFFFF, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            }
        }
    } else if (mError != ERROR_NONE) {
        if (mFont) {
            atn::GraphicsDevice* device = atn::GraphicsDevice::Order();
            device->mClearColor = atn::Color(0.0f, 0.0f, 0.0f, 1.0f).ToArgb();
            device->BeginFrame();
            device->ResetViewport();
            for (unsigned int i = 0; i < 4; i++) {
                DrawString(50, i * 30 + 50, sErrorTexts[atn::GetLangType()][mError][i]);
            }
            device->EndFrame();
            device->SetSkipOddRetrace(1);
        } else if (!mIsLayoutReady || mErrorLayout->IsFreezeTask()) {
            LoadSystemFont();
        }
    }
}

void ErrorManager::LoadSystemFont() {
    if (OSGetFontEncode() == OS_FONT_ENCODE_SJIS) {
        mFont.reset((OSFontHeader*)new (MEMORY_TAG_1, "", "", 0) unsigned char[OS_FONT_SIZE_SJIS]);
    } else {
        mFont.reset((OSFontHeader*)new (MEMORY_TAG_1, "", "", 0) unsigned char[OS_FONT_SIZE_ANSI]);
    }
    OSInitFont(mFont.get());

    Mtx44 projection;
    const tns::widescreen::Edges edges = tns::widescreen::getWindowEdges(
        (float)atn::GraphicsDevice::instance_->GetWidth(), (float)atn::GraphicsDevice::instance_->GetHeight());
    C_MTXOrtho(projection, edges.top, edges.bottom, edges.left, edges.right, 0.0f, -100.0f);
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
    Mtx modelView;
    PSMTXIdentity(modelView);
    GXLoadPosMtxImm(modelView, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_S16, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_S16, 0);
}

void ErrorManager::DrawChar(int x, int y, int u, int v) {
    s16 left = x;
    s16 right = left + mFont->cellWidth;
    s16 top = y;
    s16 bottom = top + mFont->cellHeight;
    s16 textureLeft = u;
    s16 textureRight = u + mFont->cellWidth;
    s16 textureTop = v;
    s16 textureBottom = v + mFont->cellHeight;
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3s16(left, top, 0);
    GXTexCoord2s16(textureLeft, textureTop);
    GXPosition3s16(right, top, 0);
    GXTexCoord2s16(textureRight, textureTop);
    GXPosition3s16(right, bottom, 0);
    GXTexCoord2s16(textureRight, textureBottom);
    GXPosition3s16(left, bottom, 0);
    GXTexCoord2s16(textureLeft, textureBottom);
    GXEnd();
}

void ErrorManager::ShowSaveError(int error) {
    if (!mIsLayoutReady) {
        return;
    }
    if (error == ERROR_NAND_BROKEN2 || error == ERROR_NAND_BROKEN || error == ERROR_OPEN_DATA_MANAGER) {
        for (int i = 0; i < 2; i++) {
            wchar_t text[0x100];
            ConvertMessage(text, sErrorTexts[atn::GetLangType()][error][i], 0x100);
            mChoiceLayout->mData.mVars.SetVariableString(sChoiceTextVars[i], text);
        }
        mChoiceLayout->SetTimerStep(1.0f);
        mChoiceLayout->SetTimer(0.0f);
        mChoiceLayout->MeltTask();
        mCursorLayout->SetTimerStep(1.0f);
        mCursorLayout->SetTimer(0.0f);
        mCursorLayout->MeltTask();
        mChoice = 1;
        UpdateCursor();
    } else {
        for (int i = 0; i < 4; i++) {
            wchar_t text[0x100];
            ConvertMessage(text, sErrorTexts[atn::GetLangType()][error][i], 0x100);
            mSaveErrorLayout->mData.mVars.SetVariableString(sErrorTextVars[i], text);
        }
        mSaveErrorLayout->SetTimerStep(1.0f);
        mSaveErrorLayout->SetTimer(0.0f);
        mSaveErrorLayout->MeltTask();
        mChoice = 0;
    }
}

void ErrorManager::UpdateCursor() {
    if (!mIsLayoutReady) {
        return;
    }
    if (mChoiceLayout->IsFreezeTask()) {
        return;
    }
    atn::D2ARect rect;
    if (mChoice == 0) {
        rect = mChoiceLayout->GetRect("cursor_point0");
    } else {
        rect = mChoiceLayout->GetRect("cursor_point1");
    }
    mCursorLayout->mData.mVars.SetVariablePos("cursor_pos", rect.mX, 0);
    mCursorLayout->mData.mVars.SetVariablePos("cursor_pos", rect.mY, 1);
    mCursorLayout->mData.mVars.SetVariablePos("cursor_pos", rect.mZ, 4);
    mCursorLayout->mData.mVars.SetVariableFloat("wRate", rect.mWidth);
    mCursorLayout->mData.mVars.SetVariableFloat("hRate", rect.mHeight);

    atn::Pad* pad = atn::Pad::instance_;
    if (pad == 0) {
        return;
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_UP) || pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
        mChoice--;
        if (mChoice < 0) {
            mChoice += 2;
        }
        atn::SE::Play("SE_UICOM_003", 1.0f, 0, -1);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
               pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
        mChoice++;
        if (mChoice >= sizeof(sChoiceTextVars) / sizeof(sChoiceTextVars[0])) {
            mChoice -= 2;
        }
        atn::SE::Play("SE_UICOM_003", 1.0f, 0, -1);
    }
}

void ErrorManager::CloseMessage() {
    if (!mIsLayoutReady) {
        return;
    }
    if (!mSaveErrorLayout->IsFreezeTask()) {
        mSaveErrorLayout->SetTimerStep(-1.0f);
    }
    if (!mChoiceLayout->IsFreezeTask()) {
        mChoiceLayout->SetTimerStep(-1.0f);
    }
    if (!mCursorLayout->IsFreezeTask()) {
        mCursorLayout->FreezeTask();
    }
    mIsSaveErrorClosing = 1;
}
