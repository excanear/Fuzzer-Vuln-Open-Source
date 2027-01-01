// text_ui.h
#ifndef TEXT_UI_H
#define TEXT_UI_H

#include "ui_base.h"

class TextUI : public UI
{
public:
    TextUI();
    void update_stats(const FuzzStats &stats) override { stats_ = stats; }
    void display() override;

private:
    FuzzStats stats_;
    bool is_console_;
};

#endif
