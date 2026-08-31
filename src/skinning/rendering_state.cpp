/**
 * @file rendering_state.cpp
 * @brief Rendering state filling and scratch buffer management implementation.
 */
#include "rendering_state.h"
#include "skin_blend.h"
#include "transform_math.h"
#include "logger.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace granny {

void SkinBlendProduceScratch(Session *session, Model *model,
                             const MaterializedMesh *owner,
                             granny_sequence lock, uint32_t pass_idx) {
  if (owner == nullptr) return;
  const uint32_t flags = session->RenderingFlags;

  std::vector<float> skinned_pos;
  std::vector<float> skinned_norm;
  if (model != nullptr) {
    SkinBlendComputeSkinnedChannels(*owner, *model, skinned_pos, skinned_norm);
  }

  // Record world-space translation for debugging.
  {
    const Model *provider = model;
    const std::vector<uint32_t> *wear_slots = nullptr;
    if (model != nullptr && model->WearNext != nullptr &&
        model->WearNext != reinterpret_cast<const uint8_t *>(&model->WearNext)) {
      provider = reinterpret_cast<const Model *>(model->WearNext);
      wear_slots = ModelWearBoneSlots(model, owner);
    }
    float first_world[3] = {0.0f, 0.0f, 0.0f};
    float bind_first[3] = {0.0f, 0.0f, 0.0f};
    uint32_t first_slot = 0xFFFFFFFFu;
    if (provider != nullptr && !owner->BoneSlotIndices.empty()) {
      first_slot = (wear_slots != nullptr && !wear_slots->empty())
                       ? (*wear_slots)[0]
                       : owner->BoneSlotIndices[0];
      float w[16];
      ModelComputeBoneWorldTransform(provider, first_slot, w);
      first_world[0] = w[4]; first_world[1] = w[5]; first_world[2] = w[6];
    }
    if (owner->BindBoneTransforms.size() >= 16) {
      bind_first[0] = owner->BindBoneTransforms[4];
      bind_first[1] = owner->BindBoneTransforms[5];
      bind_first[2] = owner->BindBoneTransforms[6];
    }
  }

  // Ensure lazy skinning deformation is evaluated prior to exporting Ch0/Ch1 pointers.
  if (owner != nullptr && model != nullptr) {
    SkinBlendEnsureApplied(*owner, *model);
  }
  const uint32_t vertex_count = (owner != nullptr) ? owner->Ch0Count : 0;
  if ((flags & 1u) != 0 && vertex_count > 0) {
    if (session->PositionScratchCount < vertex_count || session->PositionScratchPtr == 0) {
      std::free(reinterpret_cast<void *>(static_cast<uintptr_t>(session->PositionScratchPtr)));
      void *buf = std::malloc(static_cast<size_t>(vertex_count) * 12);
      session->PositionScratchPtr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf));
      session->PositionScratchCount = vertex_count;
    }
    if (session->PositionScratchPtr != 0 && !skinned_pos.empty()) {
      const size_t copy_bytes = (std::min)(static_cast<size_t>(vertex_count) * 12, skinned_pos.size() * sizeof(float));
      std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(session->PositionScratchPtr)),
                  skinned_pos.data(), copy_bytes);
    }
  }

  const uint32_t norm_count = (owner != nullptr) ? owner->Ch1Count : 0;
  if ((flags & 0x10u) != 0 && norm_count > 0) {
    if (session->NormalScratchCount < norm_count || session->NormalScratchPtr == 0) {
      std::free(reinterpret_cast<void *>(static_cast<uintptr_t>(session->NormalScratchPtr)));
      void *buf = std::malloc(static_cast<size_t>(norm_count) * 12);
      session->NormalScratchPtr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf));
      session->NormalScratchCount = norm_count;
    }
    if (session->NormalScratchPtr != 0 && !skinned_norm.empty()) {
      const size_t copy_bytes = (std::min)(static_cast<size_t>(norm_count) * 12, skinned_norm.size() * sizeof(float));
      std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(session->NormalScratchPtr)),
                  skinned_norm.data(), copy_bytes);
      if (session->Pref1 != 0) {
        float *n = reinterpret_cast<float *>(static_cast<uintptr_t>(session->NormalScratchPtr));
        // Reciprocal square root normal normalization:
        for (uint32_t i = 0; i < norm_count; ++i) {
          const float nx = n[i * 3 + 0], ny = n[i * 3 + 1], nz = n[i * 3 + 2];
          const float inv_len = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
          n[i * 3 + 0] = nx * inv_len;
          n[i * 3 + 1] = ny * inv_len;
          n[i * 3 + 2] = nz * inv_len;
        }
      }
    }
  }
}

void RenderingStateFill(Session *session, Model *model, ModelMeshEntry *mesh,
                        uint32_t pass_idx, uint32_t fresh, void *state,
                        granny_sequence lock) {
  uint32_t *dw = reinterpret_cast<uint32_t *>(state);
  const uint32_t idx = pass_idx;

  Model::MaterialTexSlot *tex_slot = nullptr;
  if (mesh != nullptr && mesh->Owner != nullptr && mesh->Owner->PassSlotCount > 0) {
    const uint32_t slot_idx = (idx < mesh->Owner->PassSlotCount) ? idx : 0;
    const uint32_t key = mesh->Owner->PassSlots[slot_idx].TextureKey;
    tex_slot = ModelMaterialSlot(model, key);
  }
  if (tex_slot != nullptr) {
    dw[5] = tex_slot->Flag == 0 ? 1 : 0;
    dw[6] = tex_slot->Cookie;
  } else {
    dw[5] = 0;
    dw[6] = 0;
  }
  dw[7] = fresh;
  alignas(16) static const float kIdentity4x4[16] = {
      1.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 1.0f, 0.0f,
      0.0f, 0.0f, 0.0f, 1.0f
  };

  const MaterializedMesh *owner = mesh ? mesh->Owner : nullptr;

  // Gate unskinned path on mesh characteristics:
  // Unskinned condition: WeightVertexCount == 0 && BoneCount < 2
  // and a non-zero per-pass entry in PassBoneIndices (+0x6C array):
  //     iVar9  = mesh->PassBoneIndices[pass];
  //     bVar4  = (MeshUnskinnedNoTies(mesh) && iVar9 != 0) ? 0 : 1;
  const bool unskinned_no_ties =
      (owner != nullptr && owner->WeightVertexCount == 0 && owner->BoneCount < 2);
  const uint32_t pass_bone_index =
      (owner != nullptr && idx < owner->PassBoneIndices.size())
          ? owner->PassBoneIndices[idx]
          : 0u;
  const int bVar4 = (unskinned_no_ties && pass_bone_index != 0) ? 0 : 1;

  if (bVar4 == 0) {
    dw[7] = 1;
    if (owner != nullptr) {
      float boneWorld[16];
      uint32_t slot_idx = (!owner->BoneSlotIndices.empty()) ? owner->BoneSlotIndices[0] : 0;
      const Model *provider = model;
      if (model->WearNext != nullptr &&
          model->WearNext != reinterpret_cast<const uint8_t *>(&model->WearNext)) {
        provider = reinterpret_cast<const Model *>(model->WearNext);
        const std::vector<uint32_t> *wear_slots =
            ModelWearBoneSlots(model, owner);
        if (wear_slots != nullptr && !wear_slots->empty()) {
          slot_idx = (*wear_slots)[0];
        }
      }
      ModelComputeBoneWorldTransform(provider, slot_idx, boneWorld);

      float skin_rot[9];
      float skin_trans[3];
      if (owner->BindBoneTransforms.size() >= 16) {
        const float *bind_rot = owner->BindBoneTransforms.data() + 7;
        const float *bind_trans = owner->BindBoneTransforms.data() + 4;
        float bind_rot_inv[9];
        Matrix3InverseF(bind_rot, bind_rot_inv);
        const float *cur_rot = boneWorld + 7;
        const float *cur_trans = boneWorld + 4;
        Matrix3x3Multiply(cur_rot, bind_rot_inv, skin_rot);
        skin_trans[0] = bind_trans[0];
        skin_trans[1] = bind_trans[1];
        skin_trans[2] = bind_trans[2];
        Matrix3x3MultiplyVec3(skin_rot, skin_trans);
        skin_trans[0] = cur_trans[0] - skin_trans[0];
        skin_trans[1] = cur_trans[1] - skin_trans[1];
        skin_trans[2] = cur_trans[2] - skin_trans[2];
      } else {
        std::memcpy(skin_rot, boneWorld + 7, sizeof(skin_rot));
        std::memcpy(skin_trans, boneWorld + 4, sizeof(skin_trans));
      }

      if (session->Pref0 != 0) { // Row-major for Direct3D
        session->UnskinnedMatrix[0] = skin_rot[0];
        session->UnskinnedMatrix[1] = skin_rot[3];
        session->UnskinnedMatrix[2] = skin_rot[6];
        session->UnskinnedMatrix[3] = 0.0f;

        session->UnskinnedMatrix[4] = skin_rot[1];
        session->UnskinnedMatrix[5] = skin_rot[4];
        session->UnskinnedMatrix[6] = skin_rot[7];
        session->UnskinnedMatrix[7] = 0.0f;

        session->UnskinnedMatrix[8] = skin_rot[2];
        session->UnskinnedMatrix[9] = skin_rot[5];
        session->UnskinnedMatrix[10] = skin_rot[8];
        session->UnskinnedMatrix[11] = 0.0f;

        session->UnskinnedMatrix[12] = skin_trans[0];
        session->UnskinnedMatrix[13] = skin_trans[1];
        session->UnskinnedMatrix[14] = skin_trans[2];
        session->UnskinnedMatrix[15] = 1.0f;
      } else { // Column-major
        session->UnskinnedMatrix[0] = skin_rot[0];
        session->UnskinnedMatrix[1] = skin_rot[1];
        session->UnskinnedMatrix[2] = skin_rot[2];
        session->UnskinnedMatrix[3] = skin_trans[0];

        session->UnskinnedMatrix[4] = skin_rot[3];
        session->UnskinnedMatrix[5] = skin_rot[4];
        session->UnskinnedMatrix[6] = skin_rot[5];
        session->UnskinnedMatrix[7] = skin_trans[1];

        session->UnskinnedMatrix[8] = skin_rot[6];
        session->UnskinnedMatrix[9] = skin_rot[7];
        session->UnskinnedMatrix[10] = skin_rot[8];
        session->UnskinnedMatrix[11] = skin_trans[2];

        session->UnskinnedMatrix[12] = 0.0f;
        session->UnskinnedMatrix[13] = 0.0f;
        session->UnskinnedMatrix[14] = 0.0f;
        session->UnskinnedMatrix[15] = 1.0f;
      }
    } else {
      std::memcpy(session->UnskinnedMatrix, kIdentity4x4, sizeof(session->UnskinnedMatrix));
    }
    dw[8] = reinterpret_cast<uint32_t>(session->UnskinnedMatrix);
  } else {
    dw[7] = fresh;
    dw[8] = reinterpret_cast<uint32_t>(kIdentity4x4);
  }
  dw[9] = static_cast<uint32_t>(bVar4);
  dw[10] = pass_bone_index;

  if (fresh && owner != nullptr && bVar4 != 0) {
    SkinBlendProduceScratch(session, model, owner, lock, idx);
  }

  if (owner != nullptr) {
    dw[0xB] = (fresh != 0 && (dw[4] & 1) != 0) ? 1 : 0;
    dw[0xC] = 6;
    dw[0xD] = 3;
    dw[0xE] = owner->Ch0Count;
    dw[0xF] = 0;
    dw[0x10] = (bVar4 != 0 && session->PositionScratchPtr) ? session->PositionScratchPtr : (mesh && mesh->Ch0Data ? reinterpret_cast<uint32_t>(mesh->Ch0Data) : reinterpret_cast<uint32_t>(owner->Ch0.data()));
    dw[0x11] = fresh;
    dw[0x12] = 6;
    dw[0x13] = 3;
    dw[0x14] = owner->Ch3Count;
    dw[0x15] = 0;
    dw[0x16] = reinterpret_cast<uint32_t>(owner->Ch3.data());
    dw[0x17] = (fresh != 0 && (dw[4] & 4) != 0) ? 1 : 0;
    dw[0x18] = 6;
    dw[0x19] = 3;
    dw[0x1A] = owner->Ch3Count;
    dw[0x1B] = 0;
    dw[0x1C] = reinterpret_cast<uint32_t>(owner->Ch3.data());
    dw[0x1D] = (fresh != 0 && (dw[4] & 8) != 0) ? 1 : 0;
    dw[0x1E] = 6;
    dw[0x1F] = 3;
    dw[0x20] = owner->Ch2Count;
    dw[0x21] = 0;
    dw[0x22] = reinterpret_cast<uint32_t>(owner->Ch2.data());
    dw[0x23] = (fresh != 0 && (dw[4] & 0x10) != 0) ? 1 : 0;
    dw[0x24] = 6;
    dw[0x25] = 3;
    dw[0x26] = owner->Ch1Count;
    dw[0x27] = 0;
    dw[0x28] = (bVar4 != 0 && session->NormalScratchPtr) ? session->NormalScratchPtr : (mesh && mesh->Ch1Data ? reinterpret_cast<uint32_t>(mesh->Ch1Data) : reinterpret_cast<uint32_t>(owner->Ch1.data()));
    dw[0x29] = (fresh != 0 && (dw[4] & 0x20) != 0) ? 1 : 0;
    dw[0x2A] = 3;
    dw[0x2B] = 3;
    dw[0x2D] = 0;
    if (idx < owner->PassSlotCount) {
      const MaterializedMesh::PassSlot &slot = owner->PassSlots[idx];
      dw[0x2C] = slot.IndexCount / 3;
      dw[0x2E] = slot.IndexPtr;
    } else {
      dw[0x2C] = 0;
      dw[0x2E] = 0;
    }
  } else {
    for (int i = 0xB; i <= 0x2E; ++i) dw[i] = 0;
  }

  if (tex_slot != nullptr && tex_slot->Format13 != 0) {
    dw[0x2F] = 6;
    dw[0x30] = 7;
  } else {
    dw[0x2F] = 1;
    dw[0x30] = 0;
  }
  dw[0x31] = 0;
  dw[0x32] = 0;
  session->RenderingLockedState = static_cast<uint8_t *>(state);

  {
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    float nx = 0.0f, ny = 0.0f, nz = 1.0f;
    float u = 0.0f, v = 0.0f;
    float minX = 0.0f, maxX = 0.0f, minY = 0.0f, maxY = 0.0f, minZ = 0.0f, maxZ = 0.0f;
    if (dw[0x10] != 0 && dw[0xE] > 0) {
      const float *p = reinterpret_cast<const float *>(static_cast<uintptr_t>(dw[0x10]));
      px = p[0]; py = p[1]; pz = p[2];
      minX = maxX = px;
      minY = maxY = py;
      minZ = maxZ = pz;
      for (uint32_t vi = 1; vi < dw[0xE]; ++vi) {
        float x = p[vi * 3 + 0], y = p[vi * 3 + 1], z = p[vi * 3 + 2];
        if (x < minX) minX = x; if (x > maxX) maxX = x;
        if (y < minY) minY = y; if (y > maxY) maxY = y;
        if (z < minZ) minZ = z; if (z > maxZ) maxZ = z;
      }
    }
    if (dw[0x28] != 0 && dw[0x26] > 0) {
      const float *np = reinterpret_cast<const float *>(static_cast<uintptr_t>(dw[0x28]));
      nx = np[0]; ny = np[1]; nz = np[2];
    }
    if (dw[0x22] != 0 && dw[0x20] > 0) {
      const float *uvp = reinterpret_cast<const float *>(static_cast<uintptr_t>(dw[0x22]));
      u = uvp[0]; v = uvp[1];
    }
    const float *mat = reinterpret_cast<const float *>(&dw[8]);
    float pos0[3] = {px, py, pz};
    float nrm0[3] = {nx, ny, nz};
    float uv0[2] = {u, v};
    const char *mname = (model && model->FileName && model->FileName->Data) ? model->FileName->Data : ((model && model->Name && model->Name->Data) ? model->Name->Data : "<model>");
  }
}

} // namespace granny
