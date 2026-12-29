#pragma once
#ifndef DB_VOICELENGTH_H
#define DB_VOICELENGTH_H

void LoadVoiceLength();  // 0x8021F100, name descriptive: reads /boot/voice_length_table_xx.csv

namespace db {
int GetVoiceLength(const char* name);  // 0x8021F3E8: -1 if there is none
}  // namespace db

#endif  // DB_VOICELENGTH_H
