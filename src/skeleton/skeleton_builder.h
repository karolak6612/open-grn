/**
 * @file skeleton_builder.h
 * @brief Model bone slot and skeleton hierarchy builder from parsed old-format contexts.
 */
#ifndef GRANNY_SKELETON_SKELETON_BUILDER_H
#define GRANNY_SKELETON_SKELETON_BUILDER_H

#include <cstdint>
#include "model.h"
#include "old_model.h"

namespace granny {

/**
 * @brief Materializes bone slots and hierarchy in @p model from parsed @p ctx data.
 * @param ctx        Parsed old-format context.
 * @param model      Target model to populate.
 * @param bones      Parsed bone list from chunk 0xCA5E0508.
 * @param sub_object Sub-object mapping table.
 */
void BuildModelFromContext(OldContext &ctx, Model *model,
                           const OldBoneList &bones,
                           const OldFormSub &sub_object);

} // namespace granny

#endif // GRANNY_SKELETON_SKELETON_BUILDER_H
