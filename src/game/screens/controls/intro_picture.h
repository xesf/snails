#pragma once
// Port of SnailsEngine/Screens/CommonControls: UIIntroPicture, UISnailsTitle and UIMainMenuBodyPanel.

#include "ui/controls.h"

namespace snails {

using namespace brain;

class UISnailsTitle : public UIControl {
 public:
  enum class TitleMode : u8 { Leaf, Log };
  bool with_shake = true;

  explicit UISnailsTitle(UIScreen* owner);
  TitleMode mode() const { return mode_; }
  void set_mode(TitleMode m);

 private:
  void on_shake_timer(UIControl*);
  void on_screen_start_handler(UIControl*);
  void on_after_initialize_from_content_handler(UIControl*);
  Ref<UIImage> img_leaf_;
  Ref<UITimer> shake_timer_;
  Vector2 original_scale_;
  TitleMode mode_ = TitleMode::Leaf;
};

class UIIntroPicture : public UIControl {
 public:
  struct SaveState : RefCounted {  // IntroPictureSaveState
    Vector2 cloud1_pos, cloud2_pos, cloud3_pos;
    f32 sun_light_rot = 0;
  };

  explicit UIIntroPicture(UIScreen* owner);
  void initialize_from_content() override;
  void load() override;
  void initialize();
  void update(const BrainGameTime& t) override;
  void reset_background_alpha();
  void set_background_alpha();
  void fade_in_background() { bkg_panel_->show(); }
  void fade_out_background() { bkg_panel_->hide(); }
  void show_background_panel() { bkg_panel_->set_visible(true); }
  Ref<SaveState> get_save_state() const;
  void set_save_state(const SaveState* s);
  UISnailsTitle* game_title() const { return game_title_.get(); }

 private:
  void on_initialize_from_content_handler(UIControl*);
  void update_cloud(UIImage& cloud, f32 speed, const BrainGameTime& t);
  void place_crown_shine();
  void crown_shine_on_last_frame() { place_crown_shine(); }
  BoundingSquare frame_area(i32 idx) const;
  Ref<UIImage> img_frame_, img_cloud1_, img_cloud2_, img_cloud3_, img_sun_, img_sky_, img_sun_light_, img_crown_shine_;
  Ref<UISnailsTitle> game_title_;
  Ref<UIPanel> bkg_panel_;
};

class UIMainMenuBodyPanel : public UIPanel {
 public:
  explicit UIMainMenuBodyPanel(UIScreen* owner);
  void initialize_from_content() override;
};

}  // namespace snails
