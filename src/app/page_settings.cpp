// PShare - Settings: what gets sent and how, and about.
// Copyright (C) 2026 PShare contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/app.hpp"
#include <initializer_list>
#include <utility>

namespace pshare::app
{
namespace
{
enum RowId
{
    row_auto = 1,
    row_screenshots,
    row_clips,
    row_existing,
    row_notify,
    row_retries,
    row_poll,
    row_settle,
    row_version,
    row_address,
    row_config,
    row_access,
    row_logs,
    row_controls = 100, // value rows from here on: the controls list
};

// Settings are written a moment after the last change, not on every step of
// a stepper: small writes to /data are slow.
constexpr float kSaveDelay = 0.8f;

class SettingsPage final : public Page
{
  public:
    SettingsPage()
    {
        form_.style.theme = theme();
        form_.style.panel = true;
        form_.style.on_page = false;
        form_.style.row_height = 66.0f;
        form_.style.label_size = 24.0f;
        form_.style.value_size = 22.0f;
        form_.style.highlight.kind = ui::HighlightKind::fill;
        form_.style.description_inline = true;
    }

    const char *title() const override
    {
        return "设置";
    }

    void layout(const gfx::Rect &area) override
    {
        area_ = area;
        form_.set_bounds({area.x, area.y, 1040.0f, area.h});
    }

    void enter(Context &context) override
    {
        rebuild(context);
        form_.enter();
    }

    void set_focused(bool focused) override
    {
        form_.set_active(focused);
    }

    int hints(ui::Hint *out, int capacity) const override
    {
        int n = 0;
        if (capacity >= 2)
        {
            out[n++] = {ui::Button::cross, "更改"};
            out[n++] = {ui::Button::circle, "返回"};
        }
        return n;
    }

    bool handle(const InputFrame &input, ui::Feedback &feedback, Context &context) override
    {
        if (input.is_pressed(Action::back))
            return true;
        if (input.nav == Direction::left && !form_.uses_horizontal() && !input.nav_repeat)
            return true;
        if (form_.handle(input, feedback) == ui::Event::changed)
        {
            Config &config = context.model.edit_config();
            switch (form_.changed_id())
            {
            case row_auto:
                config.auto_upload = form_.toggle_value(row_auto);
                break;
            case row_screenshots:
                config.upload_screenshots = form_.toggle_value(row_screenshots);
                break;
            case row_clips:
                config.upload_videos = form_.toggle_value(row_clips);
                break;
            case row_existing:
                config.upload_existing = form_.toggle_value(row_existing);
                break;
            case row_notify:
                config.notify = form_.toggle_value(row_notify);
                break;
            case row_retries:
                config.retries = form_.stepper_value(row_retries);
                break;
            case row_poll:
                config.poll_seconds = form_.stepper_value(row_poll);
                break;
            case row_settle:
                config.settle_seconds = form_.stepper_value(row_settle);
                break;
            case row_logs:
                config.keep_logs = form_.toggle_value(row_logs);
                break;
            default:
                return false;
            }
            save_in_ = kSaveDelay;
        }
        return false;
    }

    void update(float dt, ui::Feedback &feedback, Context &context) override
    {
        (void)feedback;
        if (save_in_ > 0.0f)
        {
            save_in_ -= dt;
            if (save_in_ <= 0.0f)
                context.model.save_config();
        }
        // Another page (Auto upload) may have turned this one.
        if (form_.toggle_value(row_auto) != context.model.config().auto_upload)
            form_.set_toggle(row_auto, context.model.config().auto_upload);
        form_.update(dt);
    }

    void draw(ui::Canvas &scene, Context &context) const override
    {
        (void)context;
        form_.draw(scene);
        // A note on the right: where the file is, for editing by hand.
        const float x = area_.x + 1080.0f;
        const float width = area_.x + area_.w - x;
        ui::Painter paint(scene.list, scene.fonts, theme(), scene.glass);
        paint.panel({x, area_.y, width, 360.0f});
        draw_icon(scene.list, Icon::settings, {x + 30.0f, area_.y + 30.0f, 44.0f, 44.0f},
                  rgb(palette::sun));
        paint.heading("手动", x + 92.0f, area_.y + 66.0f, 30.0f, rgb(palette::cream));
        ui::paragraph(scene.list, scene.fonts.regular,
                      "这里的设置都保存在 /data/pshare/config.ini。每个游戏的独立目标"
                      "写在 [title_destinations] 中，例如：PPSA01234 = telegram。",
                      x + 30.0f, area_.y + 122.0f, 20.0f, width - 60.0f, 29.0f, rgb(palette::mist),
                      8);
    }

  private:
    void rebuild(Context &context)
    {
        const Config &config = context.model.config();
        form_.clear();
        form_.add_header("发送内容");
        form_.add_toggle(row_auto, "自动发送新捕获", config.auto_upload)
            .description = "后台上传器运行时（自动上传）";
        form_.add_toggle(row_screenshots, "截图", config.upload_screenshots);
        form_.add_toggle(row_clips, "视频片段", config.upload_videos);
        form_.add_toggle(row_existing, "同时发送旧捕获", config.upload_existing)
            .description = "上传器首次运行前已有的捕获。注意：数量可能"
                           "非常多";
        form_.add_toggle(row_notify, "主机通知", config.notify).description =
            "后台上传器每次上传时显示通知";
        form_.add_header("方式");
        form_.add_stepper(row_retries, "每次上传尝试次数", config.retries, 1, 10);
        form_.add_stepper(row_poll, "检查新捕获的间隔", config.poll_seconds, 1, 60)
            .stepper.set_suffix(" s");
        form_.add_stepper(row_settle, "等待视频写入完成", config.settle_seconds, 1, 30)
            .stepper.set_suffix(" s");
        form_.add_toggle(row_logs, "保留详细日志", config.keep_logs).description =
            "/data/pshare/pshared.log";
        // Controls, so nobody has to guess. The clip player uses VLC for PS5's
        // buttons where the two apps overlap.
        int row = row_controls;
        const auto controls = [&](const char *header,
                                  std::initializer_list<std::pair<const char *, const char *>> rows)
        {
            form_.add_header(header);
            // Action rows (that do nothing) so the D-pad can scroll through them.
            for (const auto &[action, button] : rows)
                form_.add_action(row++, action).text = button;
        };
        controls("控制：视频播放器（与 VLC for PS5 类似）",
                 {{"播放 / 暂停", "叉键"},
                  {"后退 / 前进 10 秒", "左 / 右"},
                  {"后退 / 前进 30 秒", "L2 / R2"},
                  {"上一段 / 下一段视频", "L1 / R1"},
                  {"发送", "方块键"},
                  {"发送到…", "三角键"},
                  {"关闭", "圆圈键"},
                  {"显示控制说明", "任意按键"}});
        controls("控制：捕获", {{"详情：播放、发送、浏览器", "叉键"},
                                        {"发送", "方块键"},
                                        {"发送到…", "三角键"},
                                        {"全部 / 截图 / 视频", "L2 / R2"},
                                        {"游戏与排序（最新 / 最早优先）", "触摸板"},
                                        {"栏目", "L1 / R1"},
                                        {"菜单", "Options 键"}});
        controls("控制：浏览器页面（手机或电脑）",
                 {{"电脑手柄", "与这里相同"},
                  {"播放 / 暂停", "空格"},
                  {"后退 / 前进 10 秒", "左 / 右"},
                  {"后退 / 前进 30 秒", "[  ]"},
                  {"发送、发送到…", "S, T"},
                  {"较新 / 较旧捕获", ", ."},
                  {"返回捕获列表", "Esc"}});
        form_.add_header("关于");
        form_.add_value(row_version, "PShare", std::string("版本 ") + kVersion);
        form_.add_value(row_address, "主机地址",
                        context.model.local_ip().empty() ? "未连接"
                                                         : context.model.local_ip());
        form_.add_value(row_access, "文件访问",
                        context.model.environment().elevated ? "已授权" : "被拒绝");
        form_.add_value(row_config, "设置文件", context.model.environment().paths.config());
    }

    gfx::Rect area_;
    ui::Form form_;
    float save_in_ = 0.0f;
};
} // namespace

std::unique_ptr<Page> make_settings_page()
{
    return std::make_unique<SettingsPage>();
}

} // namespace pshare::app
