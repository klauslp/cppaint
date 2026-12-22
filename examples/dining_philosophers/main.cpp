// cppaint v0.7 Example — Graphical Dining Philosophers (Canvas + Multithreading)
//
// Demonstrates:
// - Custom 2D vector drawing on cppaint::Canvas (FillEllipse, StrokeEllipse,
//   DrawLine, DrawString)
// - 5 real worker threads (std::jthread) solving the classic Dining
//   Philosophers concurrency problem deadlock-free via std::scoped_lock
// - Thread-safe UI updates via Window::Post() and clean shutdown via
//   std::stop_token

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <mutex>
#include <random>
#include <string>
#include <thread>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/canvas.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/slider.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

constexpr int kPhilosopherCount = 5;
constexpr float kPi = 3.14159265358979323846f;

enum class PhilosopherState {
  kThinking,
  kHungry,
  kEating,
};

struct TableSnapshot {
  std::array<PhilosopherState, kPhilosopherCount> states{};
  std::array<int, kPhilosopherCount> meals{};
  // -1 if fork is on the table, otherwise index of the philosopher holding it.
  std::array<int, kPhilosopherCount> fork_owner{-1, -1, -1, -1, -1};
};

// Pure C++ multithreaded simulation — zero dependency on cppaint UI types.
class DiningSimulation {
 public:
  using SnapshotCallback = std::function<void(const TableSnapshot&)>;

  ~DiningSimulation() { Stop(); }

  void Start(SnapshotCallback on_update) {
    Stop();
    on_update_ = std::move(on_update);
    paused_.store(false);
    for (int i = 0; i < kPhilosopherCount; ++i) {
      threads_[i] = std::jthread(
          [this, i](std::stop_token st) { PhilosopherLoop(i, st); });
    }
  }

  void Stop() {
    for (auto& t : threads_) {
      if (t.joinable()) {
        t.request_stop();
      }
    }
    for (auto& t : threads_) {
      if (t.joinable()) {
        t.join();
      }
    }
  }

  void SetPaused(bool paused) { paused_.store(paused); }
  bool IsPaused() const { return paused_.load(); }

  void SetSpeed(float multiplier) {
    speed_.store(std::clamp(multiplier, 0.25f, 4.0f));
  }

  void ResetMeals() {
    TableSnapshot snap;
    {
      std::lock_guard<std::mutex> lock(state_mutex_);
      snapshot_.meals.fill(0);
      snap = snapshot_;
    }
    if (on_update_) {
      on_update_(snap);
    }
  }

 private:
  void SleepResponsive(std::stop_token st, int base_ms) {
    const int scaled_ms =
        std::max(40, static_cast<int>(static_cast<float>(base_ms) / speed_.load()));
    int elapsed = 0;
    while (elapsed < scaled_ms && !st.stop_requested()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      if (!paused_.load()) {
        elapsed += 20;
      }
    }
  }

  void WaitWhilePaused(std::stop_token st) {
    while (paused_.load() && !st.stop_requested()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
  }

  void EmitUpdate(std::function<void(TableSnapshot&)> mutator) {
    TableSnapshot snap;
    {
      std::lock_guard<std::mutex> lock(state_mutex_);
      mutator(snapshot_);
      snap = snapshot_;
    }
    if (on_update_) {
      on_update_(snap);
    }
  }

  void PhilosopherLoop(int id, std::stop_token st) {
    std::mt19937 rng(static_cast<unsigned int>(id * 7919 + 42));
    std::uniform_int_distribution<int> think_dist(400, 1100);
    std::uniform_int_distribution<int> eat_dist(400, 900);

    const int left_fork = id;
    const int right_fork = (id + 1) % kPhilosopherCount;

    while (!st.stop_requested()) {
      // 1. Thinking
      EmitUpdate([id](TableSnapshot& s) {
        s.states[id] = PhilosopherState::kThinking;
      });
      SleepResponsive(st, think_dist(rng));
      if (st.stop_requested()) break;

      // 2. Hungry
      EmitUpdate([id](TableSnapshot& s) {
        s.states[id] = PhilosopherState::kHungry;
      });
      WaitWhilePaused(st);
      if (st.stop_requested()) break;

      // 3. Acquire both forks atomically (deadlock-free via std::scoped_lock).
      {
        std::scoped_lock lock(forks_[left_fork], forks_[right_fork]);
        if (st.stop_requested()) break;

        EmitUpdate([id, left_fork, right_fork](TableSnapshot& s) {
          s.states[id] = PhilosopherState::kEating;
          s.fork_owner[left_fork] = id;
          s.fork_owner[right_fork] = id;
          ++s.meals[id];
        });

        SleepResponsive(st, eat_dist(rng));

        EmitUpdate([id, left_fork, right_fork](TableSnapshot& s) {
          s.fork_owner[left_fork] = -1;
          s.fork_owner[right_fork] = -1;
          s.states[id] = PhilosopherState::kThinking;
        });
      }
    }
  }

  std::array<std::mutex, kPhilosopherCount> forks_;
  std::array<std::jthread, kPhilosopherCount> threads_;
  std::mutex state_mutex_;
  TableSnapshot snapshot_{};
  std::atomic<bool> paused_{false};
  std::atomic<float> speed_{1.0f};
  SnapshotCallback on_update_;
};

class DiningWindow : public cppaint::Window {
 public:
  DiningWindow() {
    SetTitle("cppaint — v0.7 Dining Philosophers (Canvas + 5 Threads)");
    SetSize({640.0f, 520.0f});
    SetTheme(cppaint::Theme::Dark());

    pause_btn_.SetText("Pause");
    pause_btn_.SetTooltip("Pause or resume all 5 philosopher threads");
    pause_btn_.on_click = [this]() {
      const bool next = !simulation_.IsPaused();
      simulation_.SetPaused(next);
      pause_btn_.SetText(next ? "Resume" : "Pause");
    };

    reset_btn_.SetText("Reset Meals");
    reset_btn_.SetTooltip("Reset meal counters for all philosophers");
    reset_btn_.on_click = [this]() { simulation_.ResetMeals(); };

    speed_label_.SetText("Speed: 1.0x");
    speed_slider_.SetRange(0.5f, 3.0f);
    speed_slider_.SetStep(0.25f);
    speed_slider_.SetValue(1.0f);
    speed_slider_.on_changed = [this](float v) {
      simulation_.SetSpeed(v);
      const int tenths = static_cast<int>(std::lround(v * 10.0f));
      speed_label_.SetText("Speed: " + std::to_string(tenths / 10) + "." +
                           std::to_string(tenths % 10) + "x");
    };

    status_label_.SetText(
        "Blue = Thinking   |   Gold = Hungry   |   Green = Eating (2 forks)");

    canvas_.on_paint = [this](cppaint::IRenderContext& ctx,
                              cppaint::Rect bounds) {
      PaintScene(ctx, bounds);
    };

    toolbar_.SetSpacing(10.0f);
    toolbar_.Add(pause_btn_);
    toolbar_.Add(reset_btn_);
    toolbar_.Add(speed_label_, {.align = cppaint::Alignment::kCenter});
    toolbar_.Add(speed_slider_, {.flex = 1.0f,
                                 .align = cppaint::Alignment::kCenter});

    root_.SetPadding({14.0f, 14.0f, 14.0f, 14.0f});
    root_.SetSpacing(10.0f);
    root_.Add(toolbar_);
    root_.Add(canvas_, {.flex = 1.0f});
    root_.Add(status_label_);

    SetRoot(&root_);

    // Start 5 philosopher threads; marshal snapshots safely onto the UI thread.
    simulation_.Start([this](const TableSnapshot& snap) {
      Post([this, snap]() {
        snapshot_ = snap;
        UpdateStatusText();
        canvas_.Redraw();
      });
    });

    // UI-thread timer (100ms) for live elapsed runtime clock & smooth redraws.
    SetInterval(100, [this]() {
      if (!simulation_.IsPaused()) {
        elapsed_tenths_ += 1;
        UpdateStatusText();
        canvas_.Redraw();
      }
    });
  }

  ~DiningWindow() override { simulation_.Stop(); }

 private:
  void UpdateStatusText() {
    int total_meals = 0;
    for (int m : snapshot_.meals) {
      total_meals += m;
    }
    const int secs = elapsed_tenths_ / 10;
    status_label_.SetText(
        "Blue = Thinking  |  Gold = Hungry  |  Green = Eating    —    Meals: " +
        std::to_string(total_meals) + "  |  Time: " + std::to_string(secs) +
        "." + std::to_string(elapsed_tenths_ % 10) + "s");
  }
  void PaintScene(cppaint::IRenderContext& ctx, cppaint::Rect bounds) const {
    const cppaint::Theme& theme = ctx.CurrentTheme();
    const cppaint::Point center{bounds.width * 0.5f, bounds.height * 0.5f};
    const float radius =
        std::max(60.0f, std::min(bounds.width, bounds.height) * 0.36f);
    const float table_r = radius * 0.54f;
    const float phil_r = std::clamp(radius * 0.23f, 24.0f, 38.0f);

    // Subtle canvas background card.
    ctx.FillRoundedRect(bounds, theme.corner_radius, theme.bg_control);
    ctx.StrokeRoundedRect(bounds, theme.corner_radius, theme.border, 1.0f);

    // Round dining table.
    ctx.FillEllipse(center, table_r, table_r, theme.bg_window);
    ctx.StrokeEllipse(center, table_r, table_r, theme.border, 2.0f);
    ctx.DrawString("Table",
                   {center.x - 40.0f, center.y - 12.0f, 80.0f, 24.0f},
                   theme.DefaultFont(), theme.text_disabled,
                   cppaint::TextAlignment::kCenter,
                   cppaint::TextAlignment::kCenter);

    // Precompute philosopher positions.
    std::array<cppaint::Point, kPhilosopherCount> phil_pos{};
    for (int i = 0; i < kPhilosopherCount; ++i) {
      const float angle =
          -kPi * 0.5f + static_cast<float>(i) * (2.0f * kPi / kPhilosopherCount);
      phil_pos[i] = {center.x + std::cos(angle) * radius,
                     center.y + std::sin(angle) * radius};
    }

    // Draw the 5 forks between philosophers.
    const cppaint::Color fork_free = theme.text_disabled;
    const cppaint::Color fork_held = cppaint::Color::FromRgba8(46, 213, 115);

    for (int f = 0; f < kPhilosopherCount; ++f) {
      const float angle =
          -kPi * 0.5f +
          (static_cast<float>(f) - 0.5f) * (2.0f * kPi / kPhilosopherCount);
      const cppaint::Point fork_inner{
          center.x + std::cos(angle) * (table_r * 0.48f),
          center.y + std::sin(angle) * (table_r * 0.48f)};
      const cppaint::Point fork_outer{
          center.x + std::cos(angle) * (table_r * 0.88f),
          center.y + std::sin(angle) * (table_r * 0.88f)};

      const int owner = snapshot_.fork_owner[f];
      if (owner >= 0 && owner < kPhilosopherCount) {
        // Draw line showing the philosopher holding this fork.
        ctx.DrawLine(fork_outer, phil_pos[owner], fork_held, 3.0f);
        ctx.FillEllipse(fork_outer, 4.5f, 4.5f, fork_held);
      } else {
        ctx.DrawLine(fork_inner, fork_outer, fork_free, 2.5f);
      }
    }

    // Draw the 5 philosophers.
    static constexpr std::array<const char*, kPhilosopherCount> kNames{
        "Aristotle", "Plato", "Socrates", "Kant", "Descartes"};

    cppaint::FontDesc label_font = theme.DefaultFont();
    label_font.size = 12.0f;

    for (int i = 0; i < kPhilosopherCount; ++i) {
      cppaint::Color fill = cppaint::Color::FromRgba8(76, 154, 255);  // Thinking
      const char* state_str = "Think";
      if (snapshot_.states[i] == PhilosopherState::kHungry) {
        fill = cppaint::Color::FromRgba8(245, 185, 66);  // Hungry
        state_str = "Hungry";
      } else if (snapshot_.states[i] == PhilosopherState::kEating) {
        fill = cppaint::Color::FromRgba8(46, 213, 115);  // Eating
        state_str = "Eating";
      }

      const cppaint::Point p = phil_pos[i];
      if (snapshot_.states[i] == PhilosopherState::kEating) {
        // Subtle pulsing halo driven by the UI-thread SetInterval timer.
        const float pulse =
            4.0f + 3.0f * std::sin(static_cast<float>(elapsed_tenths_) * 0.45f);
        cppaint::Color halo = fill;
        halo.a = 0.35f;
        ctx.FillEllipse(p, phil_r + pulse, phil_r + pulse, halo);
      }
      ctx.FillEllipse(p, phil_r, phil_r, fill);
      ctx.StrokeEllipse(p, phil_r, phil_r, theme.text_primary, 1.5f);

      const cppaint::Color dark_text = cppaint::Color::FromRgba8(20, 22, 26);
      ctx.DrawString(state_str,
                     {p.x - phil_r, p.y - 14.0f, phil_r * 2.0f, 16.0f},
                     label_font, dark_text, cppaint::TextAlignment::kCenter,
                     cppaint::TextAlignment::kCenter);
      ctx.DrawString("#" + std::to_string(snapshot_.meals[i]),
                     {p.x - phil_r, p.y + 1.0f, phil_r * 2.0f, 16.0f},
                     label_font, dark_text, cppaint::TextAlignment::kCenter,
                     cppaint::TextAlignment::kCenter);

      // Philosopher name just below the circle.
      ctx.DrawString(kNames[i],
                     {p.x - 50.0f, p.y + phil_r + 3.0f, 100.0f, 18.0f},
                     label_font, theme.text_primary,
                     cppaint::TextAlignment::kCenter,
                     cppaint::TextAlignment::kCenter);
    }
  }

  DiningSimulation simulation_;
  TableSnapshot snapshot_{};
  int elapsed_tenths_ = 0;

  cppaint::VBox root_;
  cppaint::HBox toolbar_;
  cppaint::Button pause_btn_;
  cppaint::Button reset_btn_;
  cppaint::Label speed_label_;
  cppaint::Slider speed_slider_;
  cppaint::Canvas canvas_;
  cppaint::Label status_label_;
};

}  // namespace

int main() {
  cppaint::Application app;
  DiningWindow window;
  window.Show();
  return app.Run();
}
