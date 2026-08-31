/**
 * @file rendering_state.h
 * @brief Rendering state packaging, vertex scratch buffer production, and texture binding.
 */
#ifndef GRANNY_SKINNING_RENDERING_STATE_H
#define GRANNY_SKINNING_RENDERING_STATE_H

#include <cstdint>
#include <granny/abi/granny_types.h>
#include "session.h"
#include "model.h"
#include "mesh_geometry.h"

namespace granny {

/**
 * @brief Produces skinned vertex scratch buffers for a mesh render pass.
 * @param session  Owning session.
 * @param model    Owning model.
 * @param owner    Materialized mesh geometry.
 * @param lock     Sequence handle lock.
 * @param pass_idx Render pass index.
 */
void SkinBlendProduceScratch(Session *session, Model *model,
                             const MaterializedMesh *owner,
                             granny_sequence lock, uint32_t pass_idx);

/**
 * @brief Fills the 0x5C/0x68-byte granny_rendering_state buffer consumed by the game engine.
 * @param session  Owning session.
 * @param model    Owning model.
 * @param mesh     Model mesh entry descriptor.
 * @param pass_idx Render pass index.
 * @param fresh    Flag indicating if state is newly bound.
 * @param state    Output rendering state struct buffer.
 * @param lock     Sequence handle lock.
 */
void RenderingStateFill(Session *session, Model *model, ModelMeshEntry *mesh,
                        uint32_t pass_idx, uint32_t fresh, void *state,
                        granny_sequence lock);

} // namespace granny

#endif // GRANNY_SKINNING_RENDERING_STATE_H
