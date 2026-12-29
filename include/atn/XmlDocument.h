#pragma once
#ifndef ATN_XMLDOCUMENT_H
#define ATN_XMLDOCUMENT_H

#include "std/basic_string.h"
#include "std/ostream.h"
#include "std/vector.h"

namespace atn {

// An XML text as a tree. The game does not use it, the linker removed all of it; the developers' viewers in
// LastWorld_tools.rso save and load their settings with it. The names, the layout and the inline functions of XmlNode,
// XmlAttribute, XmlElement and XmlDocument are those of the module, unless a comment says something else.
//
// The module takes the vtables of XmlAttribute and XmlElement from the game, but makes that of XmlNode itself. So the
// two have a virtual function that is not inline. That it writes the text is inferred, its name is descriptive.
class XmlNode {
public:
    // The name of the enum is in the debug symbols of the module. Their size fits three enumerators with 33 characters,
    // as these have; their names and the order of the last two are not proven. Only the 0 is in the code there.
    enum TYPE { TYPE_ELEMENT = 0, TYPE_TEXT = 1, TYPE_COMMENT = 2 };

    explicit XmlNode(TYPE type) : mType(type) {}
    virtual ~XmlNode() {}
    virtual void Write(std::ostream& stream, int depth) const = 0;

    TYPE GetType() const { return mType; }

private:
    TYPE mType;  // +0x04
};

class XmlAttribute {
public:
    XmlAttribute(const char* name, const std::string& value) : mName(name), mValue(value) {}
    virtual ~XmlAttribute() {}
    virtual void Write(std::ostream& stream) const;

    const std::string& GetName() const { return mName; }  // not in the module, like that of XmlElement
    const std::string& GetValue() const { return mValue; }

private:
    std::string mName;   // +0x04
    std::string mValue;  // +0x10
};

// Not in the module: reconstructed from the texts "<!--" and "-->", the name is descriptive.
class XmlComment : public XmlNode {
public:
    explicit XmlComment(const char* text) : XmlNode(TYPE_COMMENT), mText(text) {}
    virtual void Write(std::ostream& stream, int depth) const;

private:
    std::string mText;
};

// Not in the module: XmlElement has no text there, so a text is a node of its own like for XmlReader. The name is
// descriptive.
class XmlText : public XmlNode {
public:
    explicit XmlText(const char* text) : XmlNode(TYPE_TEXT), mText(text) {}
    virtual void Write(std::ostream& stream, int depth) const;

private:
    std::string mText;
};

// sizeof 0x2C. The module also calls GetAttribute(const char*) and GetChildElement(const char*); they leave no trace
// here.
class XmlElement : public XmlNode {
public:
    explicit XmlElement(const char* name) : XmlNode(TYPE_ELEMENT), mName(name) {}
    virtual ~XmlElement() {
        for (unsigned int i = 0; i < mChildNodes.size(); i++) {
            delete mChildNodes[i];
        }
        for (unsigned int i = 0; i < mAttributes.size(); i++) {
            delete mAttributes[i];
        }
    }
    virtual void Write(std::ostream& stream, int depth) const;

    const std::string& GetName() const { return mName; }
    const std::vector<XmlNode*>& GetChildNodes() const { return mChildNodes; }
    void AddAttribute(XmlAttribute* attribute);
    void AddChildNode(XmlNode* node);

private:
    std::string mName;                       // +0x08
    std::vector<XmlAttribute*> mAttributes;  // +0x14
    std::vector<XmlNode*> mChildNodes;       // +0x20
};

}  // namespace atn

#endif  // ATN_XMLDOCUMENT_H
