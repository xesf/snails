#include "stage_objects/stage_object_factory.h"

namespace snails {
namespace stage_object_factory {

Ref<StageObject> create(StageObjectType type) {
  switch (type) {
    default: return make_ref<StageObject>(type);  // not ported yet
  }
}

}  // namespace stage_object_factory
}  // namespace snails
