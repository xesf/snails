#include "stage_objects/stage_object_factory.h"

#include "stage_objects/basic_objects.h"
#include "stage_objects/box.h"
#include "stage_objects/dynamite_box.h"
#include "stage_objects/explosion.h"
#include "stage_objects/salt_trampoline_pickable.h"
#include "stage_objects/stage_prop.h"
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
    default: return make_ref<StageObject>(type);  // not ported yet
  }
}

}  // namespace stage_object_factory
}  // namespace snails
