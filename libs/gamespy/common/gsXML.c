#include "gsXML.h"

// Only the first two members are used by the functions that are left in the game.
typedef struct GSIXmlStreamWriter {
    char* mBuffer;
    int mLen;
} GSIXmlStreamWriter;

const char* gsXmlWriterGetData(GSXmlStreamWriter stream) {
    GSIXmlStreamWriter* writer = (GSIXmlStreamWriter*)stream;
    return writer->mBuffer;
}

int gsXmlWriterGetDataLength(GSXmlStreamWriter stream) {
    GSIXmlStreamWriter* writer = (GSIXmlStreamWriter*)stream;
    return writer->mLen;
}

void gsXmlFreeWriter(GSXmlStreamWriter stream) {
    GSIXmlStreamWriter* writer = (GSIXmlStreamWriter*)stream;
    if (writer == NULL) {
        return;
    }
    gsifree(writer->mBuffer);
    gsifree(writer);
}
