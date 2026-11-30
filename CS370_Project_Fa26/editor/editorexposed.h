//
// Created by ethan on 11/30/2026.
//

#ifndef CS370_FA26_EDITOREXPOSED_H
#define CS370_FA26_EDITOREXPOSED_H

#include "property.h"

struct EditorExposed {
    virtual ~EditorExposed() = default;
    virtual void collect_properties(std::vector<Property>& out) = 0;
};


#endif //CS370_FA26_EDITOREXPOSED_H
