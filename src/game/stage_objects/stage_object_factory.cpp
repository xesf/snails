#include "stage_objects/stage_object_factory.h"

#include "stage_objects/basic_objects.h"
#include "stage_objects/box.h"
#include "stage_objects/dynamite_box.h"
#include "stage_objects/explosion.h"
#include "stage_objects/salt_trampoline_pickable.h"
#include "stage_objects/stage_prop.h"
#include "stage_objects/switches.h"
#include "stage_objects/liquids.h"
#include "stage_objects/lasers.h"
#include "stage_objects/lights.h"
#include "stage_objects/snail.h"
#include "stage_objects/tutorial_sign.h"

namespace snails {
namespace stage_object_factory {

Ref<StageObject> create(StageObjectType type) {
  switch (type) {
    case StageObjectType::Snail: return make_ref<Snail>();
    case StageObjectType::SnailKing: return make_ref<SnailKing>();
    case StageObjectType::EvilSnail: return make_ref<EvilSnail>();
    case StageObjectType::Prop: return make_ref<Prop>();
    case StageObjectType::Slime: return make_ref<Slime>();
    case StageObjectType::Apple: return make_ref<Apple>();
    case StageObjectType::Vitamin: return make_ref<Vitamin>();
    case StageObjectType::SnailCounter: return make_ref<SnailCounter>();
    case StageObjectType::StageEntrance: return make_ref<StageEntrance>();
    case StageObjectType::StageExit: return make_ref<StageExit>();
    case StageObjectType::Box: return make_ref<Box>();
    case StageObjectType::Copper: return make_ref<Copper>();
    case StageObjectType::TutorialSign: return make_ref<TutorialSign>();
    case StageObjectType::Explosion: return make_ref<Explosion>();
    case StageObjectType::Dynamite: return make_ref<Dynamite>();
    case StageObjectType::DynamiteBox: return make_ref<DynamiteBox>();
    case StageObjectType::DynamiteBoxTriggered: return make_ref<DynamiteBoxTriggered>();
    case StageObjectType::DynamiteBoxCounted: return make_ref<DynamiteBoxCounted>();
    case StageObjectType::DirectionalBox: return make_ref<DirectionalBox>();
    case StageObjectType::Salt: return make_ref<Salt>();
    case StageObjectType::Trampoline: return make_ref<Trampoline>();
    case StageObjectType::PickableObject: return make_ref<PickableObject>();
    case StageObjectType::StageProp: return make_ref<StageProp>();
    case StageObjectType::TriggerSwitch: return make_ref<SnailTriggerSwitch>();
    case StageObjectType::SnailSacrifice: return make_ref<SnailSacrificeSwitch>();
    case StageObjectType::Fire: return make_ref<Fire>();
    case StageObjectType::Spikes: return make_ref<Spikes>();
    case StageObjectType::PopUpBox: return make_ref<PopUpBox>();
    case StageObjectType::FadeInOutBox: return make_ref<FadeInOutBox>();
    case StageObjectType::InformationSign: return make_ref<InformationSign>();
    case StageObjectType::C4: return make_ref<C4>();
    case StageObjectType::Water: return make_ref<Water>();
    case StageObjectType::Acid: return make_ref<Acid>();
    case StageObjectType::Lava: return make_ref<Lava>();
    case StageObjectType::LiquidPipe: return make_ref<LiquidPipe>();
    case StageObjectType::LiquidPump: return make_ref<LiquidPump>();
    case StageObjectType::LiquidTap: return make_ref<LiquidTap>();
    case StageObjectType::WaterBubble: return make_ref<WaterBubble>();
    case StageObjectType::SnailShell: return make_ref<SnailShell>();
    case StageObjectType::LaserBeam: return make_ref<LaserBeam>();
    case StageObjectType::Lamp: return make_ref<Lamp>();
    case StageObjectType::FlameLight: return make_ref<FlameLight>();
    case StageObjectType::LaserBeamMirror: return make_ref<LaserBeamMirror>();
    case StageObjectType::LaserBeamSwitch: return make_ref<LaserBeamSwitch>();
    case StageObjectType::FixedLaserCannon: return make_ref<FixedLaserCannon>();
    case StageObjectType::ControllableLaserCannon: return make_ref<ControllableLaserCannon>();
    default: return make_ref<StageObject>(type);  // not ported yet
  }
}

}  // namespace stage_object_factory
}  // namespace snails
