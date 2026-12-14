#include "dialog.h"
#include "hud.h"
#include "spacer.h"
#include <algorithm>
#include <sstream>

namespace {
    constexpr float MIN_DIALOG_W = 440.0f;
    const vmath::vec4 ERROR_TEXT(1.0f, 0.55f, 0.45f, 1.0f);
}

Dialog::Dialog() : DockPanel(0.0f, 0.0f, MIN_DIALOG_W, 200.0f, "Dialog") {
    collapsible = false;
    resizeEdges = EDGE_NONE;
    minW = MIN_DIALOG_W;
    overlay = true;          // above every panel, hit-tested first
    modal = true;            // clicks elsewhere and editor hotkeys wait until it is answered
    set_priority(90);        // below popups (100) and the color picker (110)
    on_dismiss = [this] { cancel(); };
    on_close = [this] {
        // the X button: same as Cancel
        if (closing) return;
        pendingSubmit = nullptr;
        pendingConfirm = nullptr;
        HUD::instance().clear_focus();
        if (onCancel) { auto cb = std::move(onCancel); onCancel = nullptr; cb(); }
    };
    content->gapY = 6.0f;
    content->gapX = 8.0f;
    hide();
}

void Dialog::build(const std::string& newTitle, const std::string& message, bool withInput,
                   const std::string& okLabel, bool withCancel) {
    ++generation;
    title = newTitle;
    clear_content();
    messageLines.clear();
    input = nullptr;
    errorLabel = nullptr;
    okButton = nullptr;
    cancelButton = nullptr;
    autoSize = true;

    int row = 0;
    std::istringstream lines(message);
    for (std::string line; std::getline(lines, line);) {
        auto* l = new Label(measure_text(line, HUD_FONT * 0.8f) + HUD_PAD_X * 2.0f, 36.0f, line);
        l->textSize = HUD_FONT * 0.8f;
        l->color = vmath::vec4(0.0f, 0.0f, 0.0f, 0.0f);
        content->add(l, 0, row++, 3);
        messageLines.push_back(l);
    }
    if (withInput) {
        input = new TextField<std::string>(400.0f, HUD_CONTROL_H, "", 48, false);
        input->keepFocusOnEnter = true;
        input->onCommit = [this](const std::string&) { submit(); };
        content->add(input, 0, row++, 3, 1, Alignment::STRETCH, Alignment::START);
        errorLabel = new Label(400.0f, 30.0f, "");
        errorLabel->textSize = HUD_FONT * 0.7f;
        errorLabel->textColor = ERROR_TEXT;
        errorLabel->color = vmath::vec4(0.0f, 0.0f, 0.0f, 0.0f);
        content->add(errorLabel, 0, row++, 3);
    }
    content->add(new Spacer(MIN_DIALOG_W - 260.0f, 10.0f), 0, row);
    okButton = new Button(110.0f, 44.0f, okLabel);
    okButton->on_press = [this] { submit(); };
    content->add(okButton, 1, row);
    if (withCancel) {
        cancelButton = new Button(110.0f, 44.0f, "Cancel");
        cancelButton->on_press = [this] { cancel(); };
        content->add(cancelButton, 2, row);
    }
    closing = false;
    show();
    HUD::instance().raise(this);
    layout();
    center();
}

void Dialog::center() {
    const float sw = static_cast<float>(HUD::instance().get_screen_width());
    const float sh = static_cast<float>(HUD::instance().get_screen_height());
    if (sw > 0.0f) x = std::max(0.0f, (sw - w) * 0.5f);
    if (sh > 0.0f) y = std::max(0.0f, (sh - h) * 0.35f);
    userPlaced = false;
    layout();
}

void Dialog::ask_text(const std::string& newTitle, const std::string& prompt, const std::string& initial, Submit onSubmit,
                      const std::string& okLabel) {
    pendingConfirm = nullptr;
    pendingSubmit = std::move(onSubmit);
    build(newTitle, prompt, true, okLabel, true);
    input->set_text(initial);
    input->allSelected = !initial.empty();   // typing replaces the suggestion
    HUD::instance().focus(input);
}

void Dialog::ask_confirm(const std::string& newTitle, const std::string& message, const std::string& confirmLabel,
                         std::function<void()> onConfirm) {
    pendingSubmit = nullptr;
    pendingConfirm = std::move(onConfirm);
    build(newTitle, message, false, confirmLabel, true);
}

void Dialog::show_message(const std::string& newTitle, const std::string& message) {
    pendingSubmit = nullptr;
    pendingConfirm = nullptr;
    build(newTitle, message, false, "OK", false);
}

void Dialog::finish() {
    closing = true;
    onCancel = nullptr;
    HUD::instance().clear_focus();
    close();   // DockPanel::close -> on_close sees closing and does nothing
    closing = false;
}

void Dialog::submit() {
    if (hidden) return;
    if (pendingSubmit) {
        const unsigned gen = generation;
        Submit callback = pendingSubmit;   // copy: the callback may replace it
        const std::string error = callback(get_text());
        if (generation != gen) return;     // it opened a follow-up dialog (e.g. confirm overwrite)
        if (!error.empty()) {
            if (errorLabel) errorLabel->set_text(error);
            if (input) HUD::instance().focus(input);
            return;
        }
        pendingSubmit = nullptr;
        finish();
        return;
    }
    std::function<void()> confirm = std::move(pendingConfirm);
    pendingConfirm = nullptr;
    finish();
    if (confirm) confirm();   // may open another dialog (e.g. an error message)
}

void Dialog::cancel() {
    if (hidden) return;
    close();   // on_close clears the pending actions and runs onCancel
}
