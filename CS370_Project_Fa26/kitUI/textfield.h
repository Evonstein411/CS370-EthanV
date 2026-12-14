#ifndef CS370_FA26_TEXTFIELD_H
#define CS370_FA26_TEXTFIELD_H

#include "widget.h"
#include "rendercontext.h"
#include <string>
#include <functional>
#include <sstream>
#include <iomanip>
#include "../common/GLFWutils.h"

inline std::string format_float(float v, int precision);

template<typename T>
struct TextField : Widget {
    bool focused = false;
    bool editable = true;

    vmath::vec4 color = HUD_DROPFIELD;
    vmath::vec4 fieldColor = HUD_FIELD;
    vmath::vec4 textColor = ALT_TEXT_COLOR;
    vmath::vec4 disabledColor = HUD_DISABLED;

    std::string label;
    std::string text;
    int maxLen;
    float textSize = HUD_FONT;
    float labelW = 0.0f;
    bool isNum = false;
    bool fixedSize = false;   // keep w/h as given (tool strips) instead of sizing to the text
    bool centerText = false;  // label and text centered vertically, thin field inset
    bool keepFocusOnEnter = false;   // Enter commits but keeps typing focus (dialogs decide)
    bool allSelected = false;        // whole text selected: typing replaces it, Backspace clears it

    T* value = nullptr;
    std::function<void(const T&)> onCommit;

    TextField(float w, float h, std::string label,
              int maxLen = 16, bool isNum = false, T* value = nullptr);

    void set_editable(bool status);
    void refresh();
    void commit();
    const std::string& get_text() const;
    void set_text(std::string newText);

    void resize(const RenderContext& ctx);
    void draw_self(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
    void on_char(unsigned int charCode) override;
    void on_key(int key, int action) override;

    void set_focused(bool f) override {
        focused = f && editable;
    }

    bool is_focused() const override {
        return focused;
    }

private:
    static bool valid_number(const std::string& s);
    void draw_caret(const RenderContext& ctx, float caretX, float caretY) const;
};

// ---- implementation ----



template<typename T>
TextField<T>::TextField(float w, float h, std::string label,
                        int maxLen, bool isNum, T* value)
    : Widget(w, h), label(std::move(label)),
      maxLen(maxLen), isNum(isNum), value(value) {}

template<typename T>
void TextField<T>::set_editable(bool status) {
    editable = status;
}

template<typename T>
const std::string& TextField<T>::get_text() const {
    return text;
}

template<typename T>
bool TextField<T>::valid_number(const std::string& s) {
    if (s.empty()) return true;
    size_t i = 0;
    if (s[0] == '-') {
        if (s.size() == 1) return true;
        i = 1;
    }
    bool dot = false, digit = false;
    for (; i < s.size(); ++i) {
        if (s[i] == '.') {
            if (dot) return false;
            dot = true;
            continue;
        }
        if (s[i] < '0' || s[i] > '9') return false;
        digit = true;
    }
    return digit || dot;
}

template<typename T>
void TextField<T>::resize(const RenderContext& ctx) {
    if (fixedSize) {
        labelW = label.empty() ? 4.0f : ctx.text_width(label, textSize) + 10.0f;
        prefW = w;
        prefH = h;
        return;
    }
    if (label.empty()) {
        labelW = HUD_PAD_X;
    } else {
        labelW = ctx.text_width(label, textSize) + HUD_PAD_X * 2.0f;
        if (labelW < 36.0f) labelW = 36.0f;
    }

    float inner = ctx.text_width(text, textSize) + 12.0f;
    float minInner = ctx.text_width(" ", textSize) + 12.0f;
    if (inner < minInner) inner = minInner;

    w = labelW + inner + HUD_PAD_X;
    h = textSize + HUD_PAD_Y * 2.0f + 4.0f;
    prefW = w;
    prefH = h;
}

template<typename T>
void TextField<T>::set_text(std::string newText) {
    if (isNum && !valid_number(newText)) return;
    if (newText.length() > static_cast<size_t>(maxLen))
        newText.resize(maxLen);
    text = std::move(newText);
}

template<typename T>
void TextField<T>::draw_self(const RenderContext& ctx) {
    resize(ctx);

    const float ax = abs_x();
    const float ay = abs_y();

    vmath::mat4 model = vmath::translate(abs_x(), abs_y(), 0.0f) * vmath::scale(w, h, 1.0f);
    ctx.draw_solid_quad(color, model);
    const float inset = centerText ? 3.0f : 6.0f;
    const float textY = centerText ? ay + (h + ctx.cap_height(textSize)) * 0.5f - textSize : ay + 8.0f;
    ctx.draw_string(label, ax + (centerText ? 5.0f : 8.0f), textY, textSize);

    const float boxX = ax + labelW;
    const float boxY = ay + inset;
    float boxH = h - inset * 2.0f;
    float boxW = w - labelW - (centerText ? inset : HUD_PAD_X);
    if (boxW < HUD_PAD_X) boxW = HUD_PAD_X;
    if (boxH < HUD_PAD_Y) boxH = HUD_PAD_Y;

    vmath::mat4 boxModel = vmath::translate(boxX, boxY, 0.0f) * vmath::scale(boxW, boxH, 1.0f);
    ctx.draw_solid_quad(editable ? fieldColor : disabledColor, boxModel);

    vmath::vec4 tc = editable ? textColor : DISABLED_TEXT_COLOR;
    if (allSelected && focused && !text.empty()) {
        const float selW = ctx.text_width(text, textSize) + 4.0f;
        ctx.draw_solid_quad(vmath::vec4(0.25f, 0.45f, 0.75f, 0.85f),
                            vmath::translate(boxX + (centerText ? 2.0f : 4.0f), boxY + 2.0f, 0.0f) * vmath::scale(selW, boxH - 4.0f, 1.0f));
    }
    ctx.draw_string(text, boxX + (centerText ? 4.0f : 6.0f), centerText ? textY : boxY + 2.0f, textSize, tc);

    if (focused) {
        float textW = ctx.text_width(text, textSize);
        float caretX = boxX + (centerText ? 4.0f : 6.0f) + textW + 1.0f;
        float caretY = centerText ? boxY + 3.0f : boxY + 10.0f;
        draw_caret(ctx, caretX, caretY);
    }
}

template<typename T>
void TextField<T>::draw_caret(const RenderContext& ctx, float caretX, float caretY) const {
    if (fmod(static_cast<float>(glfwGetTime()), 1.0f) > 0.5f) return;

    constexpr float cw = 2.0f;
    float ch = centerText ? h - 12.0f : textSize - 8.0f;
    vmath::mat4 model = vmath::translate(caretX, caretY, 0.0f) * vmath::scale(cw, ch, 1.0f);
    ctx.draw_solid_quad(textColor, model);
}

template<typename T>
void TextField<T>::on_click(float mx, float my) {
    focused = hit(mx, my) && editable;
}

template<typename T>
void TextField<T>::on_char(unsigned int charCode) {
    if (!editable || !focused) return;
    if (charCode < 32 || charCode > 126) return;
    if (allSelected) { text.clear(); allSelected = false; }
    if (static_cast<int>(text.size()) >= maxLen) return;

    char c = static_cast<char>(charCode);
    if (isNum) {
        std::string next = text;
        next.push_back(c);
        if (!valid_number(next)) return;
    }
    text.push_back(c);
}

template<typename T>
void TextField<T>::on_key(int key, int action) {
    if (!focused || !editable) return;
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;
    if (key == GLFW_KEY_BACKSPACE && !text.empty()) {
        if (allSelected) text.clear();
        else text.pop_back();
        allSelected = false;
    } else if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) {
        allSelected = false;
        commit();
        if (!keepFocusOnEnter) HUD::instance().clear_focus();
    } else if (key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT || key == GLFW_KEY_HOME || key == GLFW_KEY_END) {
        allSelected = false;
    }
}

//FLOAT
template<>
inline void TextField<float>::refresh() {
    if (!value) return;
    text = format_float(*value, 3 );
}

template<>
inline void TextField<float>::commit() {
    char* end = nullptr;
    float n = strtof(text.c_str(), &end);
    if (end == text.c_str()) return;

    if (value) *value = n;
    if (onCommit) onCommit(n);
}

//INT
template<>
inline void TextField<int>::refresh() {
    if (!value) return;
    text = std::to_string(*value);
}

template<>
inline void TextField<int>::commit() {
    char* end = nullptr;
    long n = strtol(text.c_str(), &end, 10);
    if (end == text.c_str()) return;

    int v = static_cast<int>(n);
    if (value) *value = v;
    if (onCommit) onCommit(v);
}


//STRING
template<>
inline void TextField<std::string>::refresh() {
    if (!value) return;
    text = *value;
}

template<>
inline void TextField<std::string>::commit() {
    if (value) *value = text;
    if (onCommit) onCommit(text);
}



//helper/util functions
inline std::string format_float(float v, int precision = 4) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << v;
    std::string s = oss.str();

    auto dot = s.find('.');
    if (dot != std::string::npos) {
        // Only look at characters after the decimal
        auto last = s.find_last_not_of('0');
        if (last != std::string::npos && last >= dot) {
            s.erase(last + 1, std::string::npos);
            if (!s.empty() && s.back() == '.')
                s.pop_back();
        }
    }

    if (s.empty() || s == "-" || s == "-0")
        return "0";
    return s;
}

#endif