#include "db/MarketPrice.h"

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads the prices of the market. The file name is descriptive.

static const char* const sFileName = "/boot/market_price.csv";

static MarketPrice* sPrices;

void LoadMarketPrice() {
    atn::Csv csv;
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    sPrices = new (MEMORY_TAG_1, "", "", 0) MarketPrice[NUM_MARKET_ITEMS];
    int line = 0;
    do {
        if (line >= NUM_MARKET_TIMES) {
            break;
        }
        for (int i = 0; i < NUM_MARKET_ITEMS; i++) {
            MarketPrice& price = sPrices[i];
            price.mRates[line] = atn::atof(csv.GetNextCell());
        }
        line++;
    } while (csv.NextLine());
    atn::Loader::sInstance->FreeFile(data);
}

int GetMarketItemNum() { return NUM_MARKET_ITEMS; }

float GetMarketRate(int column, int line) {
    if (0 <= column && column < NUM_MARKET_ITEMS && 0 <= line && line < NUM_MARKET_TIMES) {
        return sPrices[column].mRates[line];
    }
    return 1.0f;  // BUG: the rates are percentages, 100.0f is meant
}
