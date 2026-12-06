// PShare - Auto upload: the background uploader, and the phone setup page.
// Copyright (C) 2026 PShare contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/app.hpp"

#include "pshare/core/text.hpp"

#include <cmath>

namespace pshare::app
{
namespace
{
enum RowId
{
    row_power = 1,
    row_pause = 2,
    row_auto = 3,
    row_with_app = 4,
    row_phone = 5,
    row_version = 6,
    row_through = 7,
    row_gallery = 8,
};

constexpr const char *kStartDaemonFlag = "start_uploader";
constexpr const char *kBackgroundSendsFlag = "background_sends";

class AutoPage final : public Page
{
  public:
    AutoPage()
    {
        form_.style.theme = theme();
        form_.style.panel = true;
        form_.style.on_page = false;
        form_.style.row_height = 70.0f;
        form_.style.label_size = 25.0f;
        form_.style.highlight.kind = ui::HighlightKind::fill;
        form_.style.description_inline = true;
        form_.style.label_ratio = 0.62f;
        for (ui::StatTile *tile : {&sent_, &failed_, &waiting_})
        {
            tile->style.theme = theme();
            tile->style.sparkline = false;
            tile->style.show_delta = false;
            tile->style.value_size = 52.0f;
        }
        sent_.label = "已发送";
        failed_.label = "失败";
        waiting_.label = "等待中";
        failed_.style.up_is_good = false;
    }

    const char *title() const override
    {
        return "自动上传";
    }

    void layout(const gfx::Rect &area) override
    {
        area_ = area;
        hero_ = {area.x, area.y, 700.0f, 330.0f};
        const float tile_w = (hero_.w - 2 * 20.0f) / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            ui::StatTile *tile = i == 0 ? &sent_ : (i == 1 ? &failed_ : &waiting_);
            tile->set_bounds(
                {hero_.x + i * (tile_w + 20.0f), hero_.y + hero_.h + 24.0f, tile_w, 150.0f});
        }
        form_.set_bounds({area.x + hero_.w + 40.0f, area.y, area.w - hero_.w - 40.0f, area.h});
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
            out[n++] = {ui::Button::cross, "选择"};
            out[n++] = {ui::Button::circle, "返回"};
        }
        return n;
    }

    bool handle(const InputFrame &input, ui::Feedback &feedback, Context &context) override
    {
        if (input.is_pressed(Action::back))
            return true;
        if (input.nav == Direction::left && !form_.uses_horizontal())
            return true;
        const ui::Event event = form_.handle(input, feedback);
        if (event == ui::Event::activated || event == ui::Event::changed)
        {
            Model &model = context.model;
            switch (form_.changed_id())
            {
            case row_power:
                if (model.daemon().reachable)
                    model.stop_daemon();
                else
                    model.start_daemon();
                break;
            case row_pause:
                model.pause_daemon(model.daemon().state != "paused");
                break;
            case row_auto:
                model.edit_config().auto_upload = form_.toggle_value(row_auto);
                model.save_config();
                break;
            case row_with_app:
                model.set_app_flag(kStartDaemonFlag, form_.toggle_value(row_with_app));
                model.save_config();
                break;
            case row_through:
                model.set_app_flag(kBackgroundSendsFlag, form_.toggle_value(row_through));
                model.save_config();
                break;
            case row_gallery:
                open_gallery(context, feedback);
                break;
            case row_phone:
                open_phone(context, feedback);
                break;
            default:
                break;
            }
        }
        return false;
    }

    void update(float dt, ui::Feedback &feedback, Context &context) override
    {
        (void)feedback;
        const DaemonStatus &daemon = context.model.daemon();
        // The rows follow the uploader's state.
        if (daemon.reachable != was_running_ || daemon.state != was_state_ ||
            context.model.daemon_starting() != was_starting_)
        {
            was_running_ = daemon.reachable;
            was_state_ = daemon.state;
            was_starting_ = context.model.daemon_starting();
            refresh_rows(context);
        }
        if (form_.toggle_value(row_auto) != context.model.config().auto_upload)
            form_.set_toggle(row_auto, context.model.config().auto_upload);
        // The page can come up a moment after the panel opened (pshared starting).
        if (phone_open_ && context.link_panel.is_open() && daemon.setup_port > 0 && !shown_ready_)
        {
            shown_ready_ = true;
            context.link_panel.set_link(gallery_ ? gallery_url(context) : phone_url(context));
        }
        if (!context.link_panel.is_open())
            phone_open_ = false;
        sent_.set_value(daemon.uploaded);
        failed_.set_value(daemon.failed);
        waiting_.set_value(daemon.queued);
        sent_.update(dt);
        failed_.update(dt);
        waiting_.update(dt);
        form_.update(dt);
        ring_.target = daemon.reachable ? (daemon.state == "paused" ? 0.5f : 1.0f) : 0.0f;
        ring_.update(dt, 6.0f);
    }

    void draw(ui::Canvas &scene, Context &context) const override
    {
        gfx::DrawList &list = scene.list;
        const DaemonStatus &daemon = context.model.daemon();
        ui::Painter paint(list, scene.fonts, theme(), scene.glass);
        paint.panel(hero_);

        // The state, as a ring with planes going round it while it runs.
        const float cx = hero_.x + 150.0f;
        const float cy = hero_.y + 160.0f;
        const bool running = daemon.reachable;
        const bool paused = running && daemon.state == "paused";
        const gfx::Color tone =
            running ? (paused ? rgb(palette::sun) : rgb(palette::aqua)) : rgb(palette::mist, 0.6f);
        list.glow({cx - 80.0f, cy - 80.0f, 160.0f, 160.0f}, 80.0f, 40.0f,
                  tone.with_alpha(0.18f + 0.12f * ui::breathe(scene.time)));
        list.ring(cx, cy, 96.0f, 3.0f, rgb(0xffffff, 0.12f));
        list.arc(cx, cy, 99.0f, 9.0f, scene.time * (paused ? 0.0f : 1.4f), 6.2832f * ring_.value,
                 tone);
        const float orbit = scene.time * (running && !paused ? 1.4f : 0.0f) + 6.2832f * ring_.value;
        if (running)
            draw_plane(list, cx + std::sin(orbit) * 96.0f, cy - std::cos(orbit) * 96.0f, 16.0f,
                       orbit, rgb(palette::cream), rgb(palette::sun));
        draw_icon(list, running ? (paused ? Icon::clock : Icon::auto_upload) : Icon::lock,
                  {cx - 44.0f, cy - 44.0f, 88.0f, 88.0f}, tone);

        const float x = hero_.x + 290.0f;
        std::string state = "关闭";
        if (context.model.daemon_starting())
            state = "启动中…";
        else if (paused)
            state = "已暂停";
        else if (running)
            state = daemon.state == "uploading" ? "发送中" : "监控中";
        paint.heading(state, x, hero_.y + 110.0f, 54.0f, rgb(palette::cream));
        std::string line;
        if (running && daemon.started > 0)
            line = "适用于 " + friendly_duration(context.now - daemon.started) + "，版本 " +
                   daemon.version;
        else if (!running)
            line = "新的捕获不会自动发送";
        ui::text(list, scene.fonts.regular, line, x, hero_.y + 152.0f, 22.0f, rgb(palette::mist));
        const char *explain =
            running ? "关闭 PShare 后它仍会继续运行，直到主机重启，"
                      "并在每张截图和每段视频保存后立即发送。"
                    : "开启后，每张新截图和每段新视频都会在"
                      "保存后立即发送，即使你关闭了 PShare。";
        ui::paragraph(list, scene.fonts.regular, explain, x, hero_.y + 200.0f, 21.0f,
                      hero_.x + hero_.w - 36.0f - x, 30.0f, rgb(palette::cream, 0.86f), 4);

        sent_.draw(scene);
        failed_.draw(scene);
        waiting_.draw(scene);

        // The last thing it did.
        float y = hero_.y + hero_.h + 24.0f + 150.0f + 52.0f;
        if (!daemon.last_error.empty())
        {
            draw_icon(list, Icon::cross, {hero_.x, y - 22.0f, 26.0f, 26.0f}, rgb(0xff8a95));
            ui::text(list, scene.fonts.regular,
                     scene.fonts.regular.font->fit("最近的问题：" + daemon.last_error, 21.0f,
                                                   hero_.w - 40.0f),
                     hero_.x + 38.0f, y, 21.0f, rgb(0xff8a95));
            y += 40.0f;
        }
        if (!daemon.last_link.empty())
        {
            draw_icon(list, Icon::link, {hero_.x, y - 22.0f, 26.0f, 26.0f}, rgb(palette::aqua));
            ui::text(list, scene.fonts.mono,
                     scene.fonts.mono.font->fit(daemon.last_link, 20.0f, hero_.w - 40.0f),
                     hero_.x + 38.0f, y, 20.0f, rgb(palette::aqua));
        }
        form_.draw(scene);
    }

  private:
    std::string phone_url(Context &context) const
    {
        const std::string ip =
            context.model.local_ip().empty() ? "<console address>" : context.model.local_ip();
        return "http://" + ip + ":" + std::to_string(kSetupPort) + "/";
    }

    void open_phone(Context &context, ui::Feedback &feedback)
    {
        context.model.open_phone_setup();
        phone_open_ = true;
        gallery_ = false;
        shown_ready_ = context.model.daemon().setup_port > 0;
        context.link_panel.open(
            "用手机设置", shown_ready_ ? phone_url(context) : std::string(),
            "扫描二维码，或在同一网络的手机或电脑上输入该地址。"
            "可以直接粘贴 Webhook 和令牌，不必用手柄输入。"
            "页面会在 30 分钟后自动关闭。",
            feedback);
    }

    void open_gallery(Context &context, ui::Feedback &feedback)
    {
        context.model.open_phone_setup();
        phone_open_ = true;
        gallery_ = true;
        shown_ready_ = context.model.daemon().setup_port > 0;
        context.link_panel.open(
            "在手机上查看捕获", shown_ready_ ? gallery_url(context) : std::string(),
            "用同一网络的手机扫描：所有截图和视频都能"
            "直接观看或保存。页面会在 30 分钟后自动关闭。",
            feedback);
    }

    std::string gallery_url(Context &context) const
    {
        return phone_url(context) + "gallery";
    }

    void rebuild(Context &context)
    {
        form_.clear();
        form_.add_header("后台上传器");
        form_.add_action(row_power, "开启").chevron = false;
        form_.add_action(row_pause, "暂停");
        form_.add_toggle(row_auto, "自动发送", context.model.config().auto_upload)
            .description = "关闭后：pshared 仍会发现新捕获，但不会自动发送";
        form_.add_toggle(row_with_app, "PShare 启动时自动开启",
                         context.model.app_flag(kStartDaemonFlag, true));
        form_
            .add_toggle(row_through, "通过它发送上传内容",
                        context.model.app_flag(kBackgroundSendsFlag, true))
            .description = "关闭 PShare 后仍继续发送";
        form_.add_header("手机与电脑");
        ui::FormRow &phone = form_.add_action(row_phone, "用手机设置");
        phone.chevron = true;
        phone.description = "显示二维码：可用手机粘贴 Webhook 和令牌";
        ui::FormRow &gallery = form_.add_action(row_gallery, "在手机上查看捕获");
        gallery.chevron = true;
        gallery.description = "用手机或电脑浏览、观看并下载全部捕获";
        form_.add_header("关于");
        form_.add_value(row_version, "pshared",
                        std::string("port ") + std::to_string(kControlPort));
        refresh_rows(context);
    }

    void refresh_rows(Context &context)
    {
        const DaemonStatus &daemon = context.model.daemon();
        if (ui::FormRow *power = form_.row(row_power))
        {
            power->label = daemon.reachable ? "关闭" : "开启";
            power->text = context.model.daemon_starting() ? "启动中…" : "";
            power->danger = daemon.reachable;
        }
        if (ui::FormRow *pause = form_.row(row_pause))
        {
            pause->label = daemon.state == "paused" ? "继续" : "暂停";
            pause->disabled = !daemon.reachable;
        }
        if (ui::FormRow *version = form_.row(row_version))
            version->text = daemon.reachable
                                ? daemon.version + "，端口 " + std::to_string(kControlPort)
                                : "未运行";
    }

    gfx::Rect area_;
    gfx::Rect hero_;
    ui::Form form_;
    ui::StatTile sent_;
    ui::StatTile failed_;
    ui::StatTile waiting_;
    hui::tween::Spring ring_;
    bool was_running_ = false;
    bool was_starting_ = false;
    std::string was_state_;
    bool phone_open_ = false;
    bool gallery_ = false;
    bool shown_ready_ = false;
};
} // namespace

std::unique_ptr<Page> make_auto_page()
{
    return std::make_unique<AutoPage>();
}

} // namespace pshare::app
