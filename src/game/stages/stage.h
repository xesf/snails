#pragma once
// Port of SnailsEngine/Stages/Stage.cs.
//
// Ownership: the stage owns its objects (Objects and Snails hold Refs). Objects removed during play move
// to a graveyard that lives as long as the stage, so the raw pointers other objects keep (links, explosion
// sources, draw lists) never dangle within a frame.
//
// Systems not ported yet (stage sound) are absent: the calls into
// them are skipped. Without a gameplay input (the --stage development view) the cursor does nothing.

#include "audio/audio_managers.h"
#include "stages/background_layer.h"
#include "stages/board.h"
#include "stages/in_game_camera.h"
#include "stages/levels.h"
#include "stages/gameplay_recorder.h"
#include "stages/light_manager.h"
#include "stages/stage_stats.h"

namespace snails {

class StageData;
class StageObject;
class Snail;
enum class WalkDirection : i8;
class Explosion;
class GameplayInput;
class StageCursor;
class StageHUD;

class Stage {
 public:
  enum class StageLoadingContext : u8 { Gameplay, StageEditor };
  enum class MissionStateType : u8 { None, Starting, Running, Completed, Failed };
  enum class MissionFailedReasonType : u8 { Incomplete, NotEnoughSnails, TimeExpired, KingIsDead };
  enum class StageState : u8 { Startup, Playing, Paused, Ended, LoadingGameplay };

  static constexpr i32 TIME_WARP_MULTIPLIER = 4, NORMAL_TIME_MULTIPLIER = 1;
  static constexpr f64 STAGE_COMPLETION_DELAY = 3000, STAGE_COMPLETION_DELAY_MORE_SNAILS = 1000, STAGE_FAILED_DELAY = 3000,
                       STAGE_MISSION_CHECK_TIMER = 500;
  static constexpr i32 QUADTREE_MAX_OBJECTS_PER_NODE = 10, QUADTREE_MIN_NODE_SIZE = 200, QUADTREE_OBJ_LIST_COUNT = 3,
                       QUADTREE_SNAIL_LIST_IDX = 0, QUADTREE_STAGEOBJ_LIST_IDX = 1, QUADTREE_PATH_LIST_IDX = 2;
  static constexpr i32 TRANSF_EFFECT_CAMERA_SHAKE = 1;
  static constexpr i32 TILE_WIDTH = 60, TILE_HEIGHT = 60;
  static constexpr i32 BONUS_SNAILS_DELIVERED = 5, BONUS_TIME_TAKEN = 1, BONUS_UNUSED_TOOL = 5, BONUS_BRONZE_COINS = 20,
                       BONUS_SILVER_COINS = 50, BONUS_GOLD_COINS = 100;

  static Stage* current() { return current_; }
  static StageLoadingContext loading_context;

  explicit Stage(const LevelStage& level_stage);
  ~Stage();
  Stage(const Stage&) = delete;
  Stage& operator=(const Stage&) = delete;

  Delegate<void(bool, SpriteBatch&)> on_before_objects_draw;  // OnBeforeObjectsDraw(shadow, spriteBatch)

  StageState state = StageState::Startup;  // _state
  bool in_time_warp = false;
  String id, description;
  bool with_shadows = false;
  StageStats stats;
  LevelStage level_stage;
  Array<Ref<Snail>> snails;
  Array<Ref<StageObject>> objects;
  Array<StageObject*> objects_remove, links_to_remove;
  Array<Ref<StageObject>> objects_add;
  Array<StageObject*> liquid_objects;
  Array<Ref<SnailsBackgroundLayer>> layers;
  Array<StageObject*> background_objects_draw_list, foreground_objects_draw_list, foreground_water_draw_list;
  Array<ParticlesEffect*> particles;
  bool is_paused = false;
  f32* time_multiplier = nullptr;  // GameplayScreen.Instance.TimeMultiplier, when there is one
  GameplayInput* gameplay_input = nullptr;  // Stage.Input (GameplayScreen.Instance.Input)
  Vector2 background_layers_offset;
  bool has_water = false;
  bool fire_is_playing = false;
  bool with_liquids = false;
  String startup_topics_string;
  Array<i32> startup_tutorial_topics;
  Vector2 startup_center;
  i32 build_nr = 0;
  MedalScoreCriteria gold_medal_criteria, silver_medal_criteria, bronze_medal_criteria;
  LightManager light_manager;  // LightManager
  GameplayRecorder gameplay_recorder{this};

  StageData& stage_data() const;
  Board& board() { return *board_; }
  InGameCamera& camera() { return camera_; }
  SpriteBatch& sprite_batch() const;
  Color shadow_color() const;
  bool is_custom_stage() const { return level_stage.is_custom_stage; }
  const String& key() const { return level_stage.stage_key; }
  MissionStateType mission_state() const { return mission_state_; }
  void set_mission_state(MissionStateType s);
  Vector2 startup_camera_poi() const;
  const BoundingSquare& stage_area() const { return stage_area_; }  // StageHUD._stageArea
  StageHUD& hud() { return *hud_; }
  StageCursor& cursor() { return *cursor_; }
  GameplayInput* input() const { return gameplay_input; }
  Vector2 hud_center() const { return hud_center_; }

  void initialize();
  void load_content();
  i32 total_snails_to_release() const;
  void on_open_transition_ended();
  void start();
  void query_gameplay_loading_recording();
  void startup_ended();
  void handle_events(const BrainGameTime& t);
  void update(const BrainGameTime& t);
  void draw();
  void draw_board_view();  // the layers and objects without the HUD (the stage editor's view)
  void draw_for_thumbs();
  void unload_content() {}
  MissionStateType check_mission_state(MissionFailedReasonType& reason) const;
  void process_objects_to_remove();
  void process_collision_detection();
  void process_particles_to_remove();
  void add_snail(Ref<Snail> snail);
  void release_snail(Vector2 pos, WalkDirection dir, StrView snail_id);
  void release_snail_king(Vector2 pos, WalkDirection dir);
  void release_snail(Ref<Snail> snail, Vector2 pos, WalkDirection dir);
  void process_objects_to_add();
  void add_object_in_runtime(Ref<StageObject> obj);
  void remove_object(StageObject* obj);
  void remove_object_links(StageObject* obj);
  void dispose_object(StageObject* obj);
  void send_explosion_notification(Explosion* e);
  void show_tutorial_topics(const Array<i32>& ids, bool show_if_already_viewed);
  void toggle_time_warp();
  void pause_game();
  void resume_game();
  void quit_stage();
  void end_mission();
  void restart_mission();
  i32 coin_points() const;
  i32 time_points() const;
  i32 snails_delivered_points(i32& total_snails) const;
  i32 total_seconds_below_target_time() const;
  void snails_stage_stats_changed();
  i32 unused_tools_count() const;
  i32 unused_tools_points() const { return unused_tools_count() * BONUS_UNUSED_TOOL; }
  void snail_king_delivered() { stats.snail_king_delivered = true; }
  void increment_build_nr() { build_nr++; }
  StageObject* object_by_id(StrView uid) const;
  void game_lost_focus();
  void refresh_tiles() { board_->refresh_tiles(); }
  void init_from_record(const Record& r);

 private:
  void update_mission_state(const BrainGameTime& t);
  void draw_objects(bool shadow, bool for_water_shade);
  void draw_layers(LayerType type);
  void begin_stage_batch();
  void add_object(Ref<StageObject> obj, bool launch_on_add_event);
  void remove_snail(Snail* snail);
  void set_object_links();
  void compute_stage_score();

  static Stage* current_;
  Board* board_;
  StageHUD* hud_;
  StageCursor* cursor_;
  InGameCamera camera_;
  MissionStateType mission_state_ = MissionStateType::None;
  MissionFailedReasonType mission_failed_reason_ = MissionFailedReasonType::Incomplete;
  f64 mission_state_check_timer_ = 0, stage_ended_timer_ = 0, stage_completed_delay_ = 0;
  BoundingSquare stage_area_;
  Vector2 hud_center_;
  Array<Ref<StageObject>> graveyard_;
  Ref<Sample> stage_completed_sound_;
};

}  // namespace snails
