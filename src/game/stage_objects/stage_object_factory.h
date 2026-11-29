#pragma once
// Port of SnailsEngine/StageObjects/StageObjectFactory.cs: builds the object class for a type.
// Types not ported yet are created as plain StageObjects, so their stages load and draw them as sprites.

#include "stages/stage_object.h"

namespace snails {
namespace stage_object_factory {

Ref<StageObject> create(StageObjectType type);

}  // namespace stage_object_factory
}  // namespace snails
