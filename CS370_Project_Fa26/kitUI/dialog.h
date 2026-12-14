#ifndef CS370_FA26_DIALOG_H
#define CS370_FA26_DIALOG_H

#include "dockpanel.h"
#include "label.h"
#include "button.h"
#include "textfield.h"
#include <functional>
#include <string>
#include <vector>

// A small dialog with the shared DockPanel chrome (title, X, movable), drawn through the overlay
// pass so it sits above every panel. Three uses:
//   ask_text     a prompt with a text field (prefilled and selected); Enter or OK submits.
//                onSubmit returns "" to accept (the dialog closes) or an error shown in the
//                dialog, which then stays open so the name can be fixed.
//   ask_confirm  a message with a confirm button (e.g. "Delete") and Cancel.
//   show_message a message with OK.
// Escape, Cancel and X all cancel (onCancel, if set, runs).
struct Dialog : DockPanel {
    using Submit = std::function<std::string(const std::string& text)>;

    std::vector<Label*> messageLines;
    TextField<std::string>* input = nullptr;
    Label* errorLabel = nullptr;
    Button* okButton = nullptr;
    Button* cancelButton = nullptr;
    std::function<void()> onCancel;

    Dialog();

    void ask_text(const std::string& title, const std::string& prompt, const std::string& initial, Submit onSubmit,
                  const std::string& okLabel = "OK");
    void ask_confirm(const std::string& title, const std::string& message, const std::string& confirmLabel,
                     std::function<void()> onConfirm);
    void show_message(const std::string& title, const std::string& message);

    void submit();   // OK / Enter
    void cancel();   // Cancel / Escape / X
    bool is_open() const { return !hidden; }
    std::string get_text() const { return input ? input->get_text() : std::string(); }
    std::string get_error() const { return errorLabel ? errorLabel->label : std::string(); }

private:
    Submit pendingSubmit;
    std::function<void()> pendingConfirm;
    bool closing = false;
    unsigned generation = 0;   // bumped by every build(); a callback that reopened us wins

    void build(const std::string& title, const std::string& message, bool withInput,
               const std::string& okLabel, bool withCancel);
    void finish();   // hide without running onCancel
    void center();
};

#endif // CS370_FA26_DIALOG_H
