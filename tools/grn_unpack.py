#!/usr/bin/env python3
"""
@file grn_unpack.py
@brief Full semantic GRN 3D asset decoder and unpacker.

Decodes bones, meshes (vertices, normals, UVs, triangles, weights),
textures, materials, model render passes and animation transform tracks
from legacy .grn files.

The GRN container framing (signature/header/section/chunk tables) is
handled according to the standard chunk-stream layout (see grn_dump.py).
Tree reconstruction follows the container hierarchy: GrnChunkEntry
DataSize represents child count; budget = 1 + DataSize reconstructs
the node hierarchy, with leaf payload bytes read at each node's DataOffset.

Usage:
    python tools/grn_unpack.py <file.grn> [--json]
    python tools/grn_unpack.py <file.grn> --extract-textures <out>
"""


import argparse
import json
import os
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import grn_dump  # noqa: E402  (reuse the already-tested container-level walk)

# --- GrnNodeType enum -------------------------------------------------------
# Chunk type tags defined in GRN container specification.
T_FILE_DIRECTORY = 0xCA5E0000
T_NULL_FRAME_DIR = 0xCA5E0101
T_VERSION_FRAME_DIR = 0xCA5E0102
T_STANDARD_FRAME_DIR = 0xCA5E0103
T_STRING_TABLE = 0xCA5E0200
T_TEXTURE_MAP = 0xCA5E0301
T_TEXTURE_MAP_IMAGE = 0xCA5E0303
T_TEXTURE_SECTION = 0xCA5E0304
T_TEXTURE_IMAGE_SECTION = 0xCA5E0305
T_SKELETON = 0xCA5E0505
T_BONE = 0xCA5E0506
T_SKELETON_SECTION = 0xCA5E0507
T_BONE_SECTION = 0xCA5E0508
T_MESH = 0xCA5E0601
T_MESH_SECTION = 0xCA5E0602
T_MESH_VERTEX_SET = 0xCA5E0603
T_MESH_VERTEX_SET_SECTION = 0xCA5E0604
T_MESH_WEIGHTS = 0xCA5E0702
T_MESH_VERTICES = 0xCA5E0801
T_MESH_NORMALS = 0xCA5E0802
T_MESH_FIELD = 0xCA5E0803
T_MESH_FIELD_SECTION = 0xCA5E0804
T_MESH_TRIANGLES = 0xCA5E0901
T_VECTOR_CHANNEL_SECTION = 0xCA5E0A01
T_TRANSFORM_CHANNEL = 0xCA5E0B00
T_TRANSFORM_CHANNEL_SECTION = 0xCA5E0B01
T_FORM = 0xCA5E0C00
T_FORM_SECTION = 0xCA5E0C01
T_FORM_BONE_CHANNELS = 0xCA5E0C02
T_FORM_MESH = 0xCA5E0C03
T_FORM_POSE_WEIGHTS = 0xCA5E0C05
T_FORM_MESH_SECTION = 0xCA5E0C06
T_FORM_SKELETON_SECTION = 0xCA5E0C07
T_FORM_SKELETON = 0xCA5E0C08
T_FORM_MESH_BONE_SECTION = 0xCA5E0C09
T_FORM_MESH_BONE = 0xCA5E0C0A
T_MATERIAL = 0xCA5E0D00
T_MATERIAL_SECTION = 0xCA5E0D01
T_MATERIAL_SIMPLE_DIFFUSE_TEXTURE = 0xCA5E0D03
T_MODEL = 0xCA5E0E00
T_MODEL_SECTION = 0xCA5E0E01
T_RENDER_PASS = 0xCA5E0E02
T_RENDER_PASS_FIELD_SECTION = 0xCA5E0E03
T_RENDER_PASS_FIELD_ASSIGNMENT = 0xCA5E0E04
T_RENDER_PASS_FIELD_CONSTANT = 0xCA5E0E05
T_RENDER_PASS_TRIANGLES = 0xCA5E0E06
T_RENDER_PASS_SECTION = 0xCA5E0E07
T_DATA_EXTENSION = 0xCA5E0F00
T_DATA_EXTENSION_PROPERTY = 0xCA5E0F01
T_DATA_EXTENSION_PROPERTY_VALUE = 0xCA5E0F02
T_DATA_EXTENSION_SECTION = 0xCA5E0F03
T_DATA_EXTENSION_REFERENCE = 0xCA5E0F04
T_ANIMATION = 0xCA5E1200
T_ANIMATION_TRANSFORM_TRACK_SECTION = 0xCA5E1203
T_ANIMATION_TRANSFORM_TRACK_KEYS = 0xCA5E1204
T_ANIMATION_SECTION = 0xCA5E1205
T_NULL_TERMINATOR = 0xCA5EFFFF


# --- Primitive binary readers (little-endian) ----------------

def r_i32(data, off):
    """@brief Read little-endian int32."""
    return struct.unpack_from("<i", data, off)[0], off + 4


def r_u32(data, off):
    """@brief Read little-endian uint32."""
    return struct.unpack_from("<I", data, off)[0], off + 4


def r_f32(data, off):
    """@brief Read little-endian float."""
    return struct.unpack_from("<f", data, off)[0], off + 4


def r_vec3(data, off):
    """@brief Read three floats as vec3."""
    v = struct.unpack_from("<3f", data, off)
    return v, off + 12


def r_quat(data, off):
    """@brief Read four floats as xyzw quaternion."""
    v = struct.unpack_from("<4f", data, off)
    return v, off + 16


def r_mat3x3(data, off):
    """@brief Read nine floats as row-major 3x3 matrix."""
    v = struct.unpack_from("<9f", data, off)
    return v, off + 36


def r_cstr(data, off):
    """
    @brief Read NUL-terminated UTF-8 string.
    @note Reads null-terminated string.
    """
    end = data.index(b"\x00", off)
    return data[off:end].decode("utf-8", errors="replace"), end + 1


# --- Node tree builder ------------------------------------------------------


def build_tree(chunks):
    """
    @brief Reconstruct chunk tree from flat chunk table.
    @param chunks Flat chunk entries in file order.
    @return List of root nodes with children.
    @note DataSize indicates child node count.
    """

    def parse(i, budget):
        nodes = []
        consumed = 0
        n = len(chunks)
        while consumed < budget and i < n:
            entry = chunks[i]
            child_budget = entry["data_size"]
            i += 1
            children, i = parse(i, child_budget)
            tag = entry["tag"]
            if isinstance(tag, str):
                tag = int(tag, 16)  # grn_dump.py encodes tags as "0x..." strings
            nodes.append(
                {
                    "tag": tag,
                    "data_offset": entry["data_offset"],
                    "data_size": entry["data_size"],
                    "children": children,
                }
            )
            consumed += 1 + child_budget
        return nodes, i

    roots, _ = parse(0, len(chunks))
    return roots


def find_all(nodes, tag):
    return [n for n in nodes if n["tag"] == tag]


def find_one(nodes, tag):
    hits = find_all(nodes, tag)
    return hits[0] if hits else None


# --- StringTable (0xCA5E0200) -------------------------------------------------
# NumString:i32, StringDataLength:i32, NumString x NUL-terminated UTF-8.

def decode_string_table(data, node):
    off = node["data_offset"]
    num_strings, off = r_i32(data, off)
    _str_data_len, off = r_i32(data, off)
    strings = []
    for _ in range(num_strings):
        s, off = r_cstr(data, off)
        strings.append(s)
    return strings


# --- DataExtension system (0xCA5E0F00-0xCA5E0F06) -----------------------------
# DataExtension (children = DataExtensionProperty, each with ONE
# DataExtensionPropertyValue child): Property payload = StringTableIndex:i32
# (key); PropertyValue payload = Unknown:i32, StringTableIndex:i32 (value).

# Container layout for DataExtension properties and values.
T_DATA_EXTENSION_PROPERTY_SECTION = 0xCA5E0F05
T_DATA_EXTENSION_VALUE_SECTION = 0xCA5E0F06


def decode_data_extensions(data, section_root_children, strings):
    """Returns [{key: value, ...}, ...] indexed exactly like GrnFile.DataExtensions
    (0-based; on-disk DataExtensionReference values are this index + 1)."""
    dext_section = find_one(section_root_children, T_DATA_EXTENSION_SECTION)
    out = []
    if not dext_section:
        return out
    for dext in dext_section["children"]:
        if dext["tag"] != T_DATA_EXTENSION:
            continue
        props = {}
        prop_section = find_one(dext["children"], T_DATA_EXTENSION_PROPERTY_SECTION)
        prop_nodes = prop_section["children"] if prop_section else dext["children"]
        for prop in prop_nodes:
            if prop["tag"] != T_DATA_EXTENSION_PROPERTY:
                continue
            key_idx, _ = r_i32(data, prop["data_offset"])
            key = strings[key_idx] if 0 <= key_idx < len(strings) else f"<bad:{key_idx}>"
            value_section = find_one(prop["children"], T_DATA_EXTENSION_VALUE_SECTION)
            value_children = value_section["children"] if value_section else prop["children"]
            val_node = find_one(value_children, T_DATA_EXTENSION_PROPERTY_VALUE)
            value = None
            if val_node:
                voff = val_node["data_offset"]
                _unknown, voff = r_i32(data, voff)
                val_idx, voff = r_i32(data, voff)
                value = strings[val_idx] if 0 <= val_idx < len(strings) else f"<bad:{val_idx}>"
            props[key] = value
        out.append(props)
    return out


def data_extension_ref(data, node):
    """DataExtensionReference (0xCA5E0F04): DataExtensionIndex:i32, 1-based
    on disk, 0 = none. Returns 0-based index or None."""
    idx, _ = r_i32(data, node["data_offset"])
    return (idx - 1) if idx > 0 else None


def object_name(data_extensions, dext_index):
    if dext_index is None or not (0 <= dext_index < len(data_extensions)):
        return None
    return data_extensions[dext_index].get("__ObjectName")


def object_filename(data_extensions, dext_index):
    if dext_index is None or not (0 <= dext_index < len(data_extensions)):
        return None
    return data_extensions[dext_index].get("__FileName")


def find_dext_ref_child(data, node):
    ref = find_one(node["children"], T_DATA_EXTENSION_REFERENCE)
    return data_extension_ref(data, ref) if ref else None


# --- Bones (Skeleton) ---------------------------------------------------------
# Bone (0xCA5E0506): ParentIndex:i32, Position:vec3, Rotation:quat, Scale:mat3x3
# (68 bytes). Names resolved via TransformChannelSection -> TransformChannel
# (each has one DataExtensionReference child) -> FormBoneChannels (per-bone
# 1-based index into that transformChannels list).

def decode_bone_payload(data, node):
    off = node["data_offset"]
    parent_index, off = r_i32(data, off)
    position, off = r_vec3(data, off)
    rotation, off = r_quat(data, off)
    scale, off = r_mat3x3(data, off)
    return {
        "parent_index": parent_index,
        "position": position,
        "rotation_xyzw": rotation,
        "scale_3x3": scale,
    }


def decode_transform_channels(data, section_root_children):
    """TransformChannelSection(0xB01) -> TransformChannel(0xB00) x N, each
    with ONE child DataExtensionReference(0xF04). Returns
    transform_channels[i] = 0-based DataExtension index for TransformChannel
    position i. This list's 1-based position is the shared index space used
    by both FormBoneChannels and animation channelId.
    The list index is the shared 1-based space used by both, as in the
    original granny.dll."""
    tc_section = find_one(section_root_children, T_TRANSFORM_CHANNEL_SECTION)
    transform_channels = []
    if tc_section:
        for tc in tc_section["children"]:
            if tc["tag"] == T_TRANSFORM_CHANNEL:
                transform_channels.append(find_dext_ref_child(data, tc))
    return transform_channels


def decode_bones(data, section_root_children, data_extensions, all_offsets_sorted, section_end):
    skel_section = find_one(section_root_children, T_SKELETON_SECTION)
    bones = []
    if skel_section:
        skeleton = find_one(skel_section["children"], T_SKELETON)
        bone_section = find_one(skeleton["children"], T_BONE_SECTION) if skeleton else None
        if bone_section:
            for bnode in bone_section["children"]:
                if bnode["tag"] == T_BONE:
                    bones.append(decode_bone_payload(data, bnode))

    transform_channels = decode_transform_channels(data, section_root_children)

    # FormSection -> Form -> FormSkeletonSection(0xC07) -> FormSkeleton(0xC08)
    # -> FormBoneChannels: count x i32 (1-based index into transform_channels,
    # per bone in file order). Nested one level deeper than the AoM doc's
    # prose ("Form -> FormBoneChannels" directly) describes - confirmed by
    # direct tree dump on ZOMBIE.grn.
    # CORRECTED 2026-08-23: NO leading Int32 count field - another instance
    # of the same deviation already confirmed for MeshVertices/MeshNormals/
    # MeshField (see "Deviations" in docs/grn-node-format.md). The old code
    # read the first i32 as a count (observed 7 on ZOMBIE.grn) and only
    # consumed that many entries afterward - but the node's real byte span
    # is 84 i32s (336 bytes) on a file with exactly 84 bones, with NO
    # separate count prefix; the "7" was just bone[0]'s own real value.
    # This silently shifted every resolved bone name one slot early (still
    # a plausible-looking biped name at each position, which is why it went
    # unnoticed) and left every bone past the bogus "count" (77 of 84 on
    # ZOMBIE.grn) with no name at all - only surfaced once animation-track
    # bone-name matching against a SEPARATE file (GRN_assets/ZOMB_WALK_BH.grn)
    # exposed the mismatch. Count is now derived from the byte span, exactly
    # like the Mesh* nodes.
    form_section = find_one(section_root_children, T_FORM_SECTION)
    form_bone_channel_indices = []
    if form_section:
        form = find_one(form_section["children"], T_FORM)
        fsk_sec = find_one(form["children"], T_FORM_SKELETON_SECTION) if form else None
        fsk = find_one(fsk_sec["children"], T_FORM_SKELETON) if fsk_sec else None
        fbc = find_one(fsk["children"], T_FORM_BONE_CHANNELS) if fsk else None
        if fbc:
            off = fbc["data_offset"]
            end = _next_offset_after(all_offsets_sorted, off, section_end)
            count = max(0, (end - off) // 4)
            for _ in range(count):
                v, off = r_i32(data, off)
                form_bone_channel_indices.append(v)

    for i, bone in enumerate(bones):
        dext_index = None
        if i < len(form_bone_channel_indices):
            tc_idx_1based = form_bone_channel_indices[i]
            if 0 < tc_idx_1based <= len(transform_channels):
                dext_index = transform_channels[tc_idx_1based - 1]
        bone["data_extension_index"] = dext_index
        bone["name"] = object_name(data_extensions, dext_index)
    return bones


# --- Animation -------------------------------------------------------------------
# AnimationSection(0x1205) -> Animation(0x1200) ->
# AnimationTransformTrackSection(0x1203) -> AnimationTransformTrackKeys(0x1204)
# x N, one per animated bone/channel. See docs/animation.md for the full
#
# in a prior session: raw byte-scan, a third-party C# reference reader, and
#
# channelId->bone-name BINDING documented alongside it, however, was WRONG -
# see decode_transform_channels' docstring and docs/animation.md
# "Deviations" - and is corrected here.)

def decode_animation_track(data, track_node, all_offsets_sorted, section_end):
    """AnimationTransformTrackKeys(0x1204) payload (byte offsets from the
    node's own data_offset):
      +0x00 channelId:i32 (1-based - see decode_transform_channels)
      +0x04 unknown:i32
      +0x08 format_flag:i32 (0 = INTERLEAVED; nonzero, observed only as 1,
            = SPLIT - a value of 2 has been observed in the wild and is
            neither, per the real SplitTrackAccept's exact ==1 check)
      +0x0C position interpolation mode:i32 (0=copy/1=linear/2=quadratic/3=cubic)
      +0x10 quaternion interpolation mode:i32 (same encoding)
      +0x14 scale-shear interpolation mode:i32 (same encoding)
      +0x18 translation key count tc:i32
      +0x1C rotation key count rc:i32
      +0x20 scale-shear key count sc:i32
      +0x24 position time-array selector:i32 (observed always 0 in every
            fixture checked so far - i.e. always "use my own times array";
            decoded but not required for a straight read)
      +0x28 quaternion time-array selector:i32
      +0x2C scale-shear time-array selector:i32
      +0x30 padding:i32 (unmapped)
      +0x34 (52) payload start (SPLIT format only)
    SPLIT payload: translationTimes[tc] f32 + rotationTimes[rc] f32 +
    scaleShearTimes[sc] f32 + translations[tc] vec3 (12B each) +
    rotations[rc] quat-xyzw (16B each) + scaleShears[sc] row-major 3x3
    matrix (36B each: m00,m01,m02,m10,m11,m12,m20,m21,m22). Times within
    each array are non-decreasing.
    INTERLEAVED (format_flag == 0): a 12-byte header (unmapped), then
    fixed 68-byte frames until the node's own byte span ends: {time f32@0,
    translation vec3@4, rotation quat-xyzw@0x10, scaleShear row-major
    3x3@0x20 (36 bytes)}."""
    off = track_node["data_offset"]
    channel_id, _ = r_i32(data, off)
    format_flag, _ = r_i32(data, off + 8)
    end = _next_offset_after(all_offsets_sorted, off, section_end)

    if format_flag != 0:
        pos_interp, _ = r_i32(data, off + 0x0C)
        rot_interp, _ = r_i32(data, off + 0x10)
        ss_interp, _ = r_i32(data, off + 0x14)
        tc, _ = r_i32(data, off + 0x18)
        rc, _ = r_i32(data, off + 0x1C)
        sc, _ = r_i32(data, off + 0x20)
        pos_sel, _ = r_i32(data, off + 0x24)
        rot_sel, _ = r_i32(data, off + 0x28)
        ss_sel, _ = r_i32(data, off + 0x2C)

        p = off + 0x34

        def read_f32_array(count):
            nonlocal p
            out = []
            for _ in range(count):
                v, p = r_f32(data, p)
                out.append(v)
            return out

        translation_times = read_f32_array(tc)
        rotation_times = read_f32_array(rc)
        scale_shear_times = read_f32_array(sc)

        translations = []
        for _ in range(tc):
            v, p = r_vec3(data, p)
            translations.append(v)
        rotations = []
        for _ in range(rc):
            qx, p = r_f32(data, p)
            qy, p = r_f32(data, p)
            qz, p = r_f32(data, p)
            qw, p = r_f32(data, p)
            rotations.append((qx, qy, qz, qw))
        scale_shears = []
        for _ in range(sc):
            m = struct.unpack_from("<9f", data, p)
            p += 36
            scale_shears.append(m)

        return {
            "channel_id": channel_id,
            "format": "split",
            "position_interp_mode": pos_interp,
            "quaternion_interp_mode": rot_interp,
            "scale_shear_interp_mode": ss_interp,
            "position_time_selector": pos_sel,
            "quaternion_time_selector": rot_sel,
            "scale_shear_time_selector": ss_sel,
            "translation_times": translation_times,
            "rotation_times": rotation_times,
            "scale_shear_times": scale_shear_times,
            "translations": translations,
            "rotations": rotations,
            "scale_shears": scale_shears,
        }

    HEADER, FRAME = 12, 68
    span = end - off
    num_frames = max(0, (span - HEADER) // FRAME) if span > HEADER else 0
    times, translations, rotations, scale_shears = [], [], [], []
    p = off + HEADER
    for _ in range(num_frames):
        t, p2 = r_f32(data, p)
        tx, p2 = r_f32(data, p2)
        ty, p2 = r_f32(data, p2)
        tz, p2 = r_f32(data, p2)
        qx, p2 = r_f32(data, p2)
        qy, p2 = r_f32(data, p2)
        qz, p2 = r_f32(data, p2)
        qw, p2 = r_f32(data, p2)
        m = struct.unpack_from("<9f", data, p2)
        times.append(t)
        translations.append((tx, ty, tz))
        rotations.append((qx, qy, qz, qw))
        scale_shears.append(m)
        p += FRAME
    return {
        "channel_id": channel_id,
        "format": "interleaved",
        "times": times,
        "translations": translations,
        "rotations": rotations,
        "scale_shears": scale_shears,
    }


def decode_animation(data, section_root_children, data_extensions, transform_channels,
                      all_offsets_sorted, section_end):
    """AnimationSection(0x1205) -> Animation(0x1200) ->
    AnimationTransformTrackSection(0x1203) -> AnimationTransformTrackKeys x N.
    Returns None if the section has no animation (e.g. a mesh-only file),
    else {"duration": float, "tracks": [...]}. Each track's channelId is
    resolved to a bone_name via transform_channels (see
    decode_transform_channels - NOT a direct DataExtensions index)."""
    anim_section = find_one(section_root_children, T_ANIMATION_SECTION)
    if not anim_section:
        return None
    animation = find_one(anim_section["children"], T_ANIMATION)
    if not animation:
        return None
    atts = find_one(animation["children"], T_ANIMATION_TRANSFORM_TRACK_SECTION)
    if not atts:
        return None

    tracks = []
    max_time = 0.0
    for track_node in atts["children"]:
        if track_node["tag"] != T_ANIMATION_TRANSFORM_TRACK_KEYS:
            continue
        track = decode_animation_track(data, track_node, all_offsets_sorted, section_end)
        tc_idx = track["channel_id"] - 1
        dext_idx = transform_channels[tc_idx] if 0 <= tc_idx < len(transform_channels) else None
        track["bone_name"] = object_name(data_extensions, dext_idx)
        for key in ("translation_times", "rotation_times", "scale_shear_times", "times"):
            arr = track.get(key)
            if arr:
                max_time = max(max_time, arr[-1])
        tracks.append(track)
    return {"duration": max_time, "tracks": tracks}


# --- Meshes --------------------------------------------------------------------
# Mesh (0xCA5E0601) children: MeshVertexSetSection(0604) -> MeshVertexSet(0603)
# -> {MeshVertices(0801), MeshNormals(0802), MeshFieldSection(0804)->MeshField(0803)};
# MeshWeights(0702); MeshTriangles(0901); DataExtensionReference(0F04).
#
# Mesh vertex, normal, and UV payload buffers.


def _next_offset_after(all_offsets_sorted, off, end_default):
    """
    @brief Find next chunk offset after a given offset.
    @param all_offsets_sorted Sorted list of chunk data offsets.
    @param off Current offset.
    @param end_default Fallback (section end).
    @return Next offset or end_default.
    """
    import bisect

    i = bisect.bisect_right(all_offsets_sorted, off)
    return all_offsets_sorted[i] if i < len(all_offsets_sorted) else end_default


def _read_vec3_span(data, off, end):
    """
    @brief Read a span of Vec3 values.
    @param data Section buffer.
    @param off Start offset.
    @param end End offset.
    @return List of Vec3 tuples.
    """
    count = max(0, (end - off) // 12)
    out = []
    for _ in range(count):
        v, off = r_vec3(data, off)
        out.append(v)
    return out


def decode_mesh(data, mesh_node, data_extensions, all_offsets_sorted, section_end):
    verts = normals = uvs = []
    weights = None
    faces = []

    vset_sec = find_one(mesh_node["children"], T_MESH_VERTEX_SET_SECTION)
    if vset_sec:
        vset = find_one(vset_sec["children"], T_MESH_VERTEX_SET)
        if vset:
            v_node = find_one(vset["children"], T_MESH_VERTICES)
            if v_node:
                end = _next_offset_after(all_offsets_sorted, v_node["data_offset"], section_end)
                verts = _read_vec3_span(data, v_node["data_offset"], end)
            n_node = find_one(vset["children"], T_MESH_NORMALS)
            if n_node:
                end = _next_offset_after(all_offsets_sorted, n_node["data_offset"], section_end)
                normals = _read_vec3_span(data, n_node["data_offset"], end)
            field_sec = find_one(vset["children"], T_MESH_FIELD_SECTION)
            if field_sec:
                # Primary UV texture coordinate channel.
                f_node = find_one(field_sec["children"], T_MESH_FIELD)
                if f_node:
                    end = _next_offset_after(all_offsets_sorted, f_node["data_offset"], section_end)
                    # MeshField payload has a leading i32 component count
                    # before the Vector3 array; MeshVertices/Normals do not.
                    uvs = _read_vec3_span(data, f_node["data_offset"] + 4, end)

    w_node = find_one(mesh_node["children"], T_MESH_WEIGHTS)
    if w_node:
        off = w_node["data_offset"]
        count, off = r_i32(data, off)
        highest_bone_index, off = r_i32(data, off)
        highest_weight_count, off = r_i32(data, off)
        vertex_weights = []
        if 0 <= count <= 1_000_000:  # sanity guard, see module deviation note
            for _ in range(count):
                bone_count, off = r_i32(data, off)
                bone_indices = []
                wvals = []
                for _ in range(bone_count):
                    bi, off = r_i32(data, off)
                    bw, off = r_f32(data, off)
                    bone_indices.append(bi)
                    wvals.append(bw)
                vertex_weights.append({"bone_indices": bone_indices, "weights": wvals})
        weights = {
            "highest_bone_index": highest_bone_index,
            "highest_vertex_weight_count": highest_weight_count,
            "per_vertex": vertex_weights,
            "count_field_looked_sane": 0 <= count <= 1_000_000,
        }

    t_node = find_one(mesh_node["children"], T_MESH_TRIANGLES)
    if t_node:
        off = t_node["data_offset"]
        end = _next_offset_after(all_offsets_sorted, off, section_end)
        face_count = max(0, (end - off) // 24)
        for _ in range(face_count):
            idx = struct.unpack_from("<3i", data, off)
            off += 12
            nidx = struct.unpack_from("<3i", data, off)
            off += 12
            faces.append({"indices": list(idx), "normal_indices": list(nidx)})

    dext_index = find_dext_ref_child(data, mesh_node)
    bone_count = (weights["highest_bone_index"] + 1) if weights else 0
    return {
        "name": object_name(data_extensions, dext_index),
        "vertex_count": len(verts),
        "vertices": verts,
        "normals": normals,
        "uvs": [(u[0], u[1]) for u in uvs],
        "triangle_count": len(faces),
        "faces": faces,
        "weights": weights,
        # derived from MeshWeights' HighestBoneIndex - NOT a decoded bone-name
        # list. The actual per-mesh LOCAL->GLOBAL bone remap (FormMeshBone,
        # confirmed 2026-08-23 - see decode_form_mesh_bone_bindings) is
        # filled in later as "bone_index_map", below.
        "bone_count": bone_count,
        # filled in later by attach_render_pass_data()/attach_mesh_bone_bindings()
        # (need the ModelSection/FormSection subtree, not visible from here)
        # - None until then.
        "material_index": None,
        "material_name": None,
        "bone_index_map": None,
    }


def decode_meshes(data, section_root_children, data_extensions, all_offsets_sorted, section_end):
    mesh_section = find_one(section_root_children, T_MESH_SECTION)
    meshes = []
    if not mesh_section:
        return meshes
    mesh_nodes = [c for c in mesh_section["children"] if c["tag"] == T_MESH]
    for mnode in mesh_nodes:
        meshes.append(
            decode_mesh(data, mnode, data_extensions, all_offsets_sorted, section_end)
        )
    return meshes


# --- Textures / Materials -------------------------------------------------------
# TextureMapImage (0xCA5E0303) layout: Width:i32, Height:i32, FormatCode:i32.
# Format codes: 2..5 (compressed), 0,1,6 (raw RGB/RGBA), 7 (external reference).

BINK_IMAGE_MAGIC = b"BIKi"
RAW_PIXEL_FORMAT_CODES = {0, 1, 6}
BINK_PIXEL_FORMAT_CODES = {2, 3, 4, 5}


def decode_textures(data, section_root_children, data_extensions, all_offsets_sorted, section_end,
                     section_file_offset=0):
    tex_section = find_one(section_root_children, T_TEXTURE_SECTION)
    textures = []
    if not tex_section:
        return textures
    for tmap in tex_section["children"]:
        if tmap["tag"] != T_TEXTURE_MAP:
            continue
        width = height = None
        pixel_info = None
        img_sec = find_one(tmap["children"], T_TEXTURE_IMAGE_SECTION)
        if img_sec:
            img = find_one(img_sec["children"], T_TEXTURE_MAP_IMAGE)
            if img:
                off = img["data_offset"]
                width, off = r_i32(data, off)
                height, off = r_i32(data, off)
                end = _next_offset_after(all_offsets_sorted, img["data_offset"], section_end)
                trailing = end - off
                format_code = r_i32(data, off)[0] if trailing >= 4 else None
                if trailing >= 12 and data[off + 4: off + 8] == BINK_IMAGE_MAGIC:
                    compressed_size, _ = r_i32(data, off + 8)
                    pixel_info = {
                        "embedded_format": "Bink Image (BIKi)",
                        "format_code": format_code,
                        "blob_offset": off,
                        "blob_span_bytes": trailing,
                        "compressed_size_field": compressed_size,
                        # File offset of compressed image header payload.
                        "bink_source_file_offset": section_file_offset + off + 4,
                    }
                elif (
                    format_code in RAW_PIXEL_FORMAT_CODES
                    and width and height
                    and trailing >= 4 + (3 if format_code == 6 else 4) * width * height
                ):
                    bpp = 3 if format_code == 6 else 4
                    pixel_info = {
                        "embedded_format": f"raw pixels (B,G,R{',A' if bpp == 4 else ''} "
                        f"8-bit, {bpp} bytes/px)",
                        "format_code": format_code,
                        "bpp": bpp,
                        "blob_offset": off + 4,
                        "blob_span_bytes": bpp * width * height,
                        "raw_source_file_offset": section_file_offset + off + 4,
                    }
                elif trailing > 0:
                    pixel_info = {
                        "embedded_format": "none (external - resolved by the game at runtime "
                        "from its own texture corpus, see container documentation)",
                        "format_code": format_code,
                        "blob_offset": off,
                        "blob_span_bytes": trailing,
                    }
        dext_index = find_dext_ref_child(data, tmap)
        textures.append(
            {
                "name": object_name(data_extensions, dext_index),
                "file_name": object_filename(data_extensions, dext_index),
                "width": width,
                "height": height,
                "embedded_pixel_data": pixel_info,
            }
        )
    return textures


def decode_materials(data, section_root_children, data_extensions):
    mat_section = find_one(section_root_children, T_MATERIAL_SECTION)
    materials = []
    if not mat_section:
        return materials
    for mat in mat_section["children"]:
        if mat["tag"] != T_MATERIAL:
            continue
        tex_index = None
        diff = find_one(mat["children"], T_MATERIAL_SIMPLE_DIFFUSE_TEXTURE)
        if diff:
            # Diffuse texture mapping payload: {flags, textureIndex(1-based), dup}.
            flag_or_unknown, tex_index_1based, _dup = struct.unpack_from(
                "<3i", data, diff["data_offset"]
            )
            tex_index = (tex_index_1based - 1) if tex_index_1based > 0 else None
        dext_index = find_dext_ref_child(data, mat)
        materials.append(
            {
                "name": object_name(data_extensions, dext_index),
                "diffuse_texture_index": tex_index,
            }
        )
    return materials


# --- Model / RenderPass ---------------------------------------------------------

def decode_form_mesh_map(data, section_root_children):
    """
    @brief Decode FormMesh indirection to mesh indices.
    @param data Section buffer.
    @param section_root_children Root nodes.
    @return List mapping FormMesh position to 0-based mesh index.
    @note Original granny.dll: FormMesh payload is a 1-based mesh index.
    """
    form_section = find_one(section_root_children, T_FORM_SECTION)
    if not form_section:
        return []
    form = find_one(form_section["children"], T_FORM)
    if not form:
        return []
    fm_section = find_one(form["children"], T_FORM_MESH_SECTION)
    if not fm_section:
        return []
    result = []
    for fm in fm_section["children"]:
        if fm["tag"] != T_FORM_MESH:
            continue
        mesh_index_1based, _ = r_i32(data, fm["data_offset"])
        result.append(mesh_index_1based - 1)
    return result


def decode_form_mesh_bone_bindings(data, section_root_children):
    """
    @brief Decode per-mesh bone index remapping.
    @param data Section buffer.
    @param section_root_children Root nodes.
    @return Per-FormMesh list of local-to-global bone index maps.
    @note Original granny.dll: MeshWeights bone_indices are local to the
          mesh's FormMeshBone list; apply this remap to obtain global indices.
    """
    form_section = find_one(section_root_children, T_FORM_SECTION)
    if not form_section:
        return []
    form = find_one(form_section["children"], T_FORM)
    if not form:
        return []
    fm_section = find_one(form["children"], T_FORM_MESH_SECTION)
    if not fm_section:
        return []
    result = []
    for fm in fm_section["children"]:
        if fm["tag"] != T_FORM_MESH:
            continue
        fmb_sec = find_one(fm["children"], T_FORM_MESH_BONE_SECTION)
        indices = []
        if fmb_sec:
            for c in fmb_sec["children"]:
                if c["tag"] == T_FORM_MESH_BONE:
                    v, _ = r_i32(data, c["data_offset"])
                    indices.append(v)
        result.append(indices)
    return result


def decode_render_pass_triangles(data, rp_node, all_offsets_sorted=None, section_end=None):
    """
    @brief Decode RenderPassTriangles UV remapping.
    @param data Section buffer.
    @param rp_node RenderPass node.
    @param all_offsets_sorted Sorted chunk offsets (for stride selection).
    @param section_end Section end.
    @return Map face_index -> (u0, u1, u2) for textured passes.
    @note Original granny.dll: textured passes are 16 bytes per entry
          (face + 3 texcoords), untextured passes are 4 bytes (face only).
          `all_offsets_sorted`/`section_end` (optional, for the span-aware
          check) let this pick the right stride BEFORE reading rather than
          reading garbage or crashing; when omitted, falls back to the old
          behavior (assume the 16-byte form) for callers that haven't threaded
          those through yet. Do NOT confuse this with MeshTriangles' own
          Indices/NormalIndices - those are a different, redundant-looking
          24-byte record with no count prefix (see decode_mesh).
    """
    rpt = find_one(rp_node["children"], T_RENDER_PASS_TRIANGLES)
    if not rpt:
        return {}
    off = rpt["data_offset"]
    count, val_off = r_i32(data, off)

    stride = 16
    if all_offsets_sorted is not None and section_end is not None:
        available = _next_offset_after(all_offsets_sorted, off, section_end) - val_off
        if count * 16 > available and count * 4 <= available:
            stride = 4

    result = {}
    read_off = val_off
    for _ in range(count):
        if read_off + stride > len(data):
            break  # defensive: never read past the buffer even if the
                   # stride guess above was still wrong for some file
        if stride == 16:
            face_index, o2 = r_i32(data, read_off)
            a, o2 = r_i32(data, o2)
            b, o2 = r_i32(data, o2)
            c, o2 = r_i32(data, o2)
            result[face_index] = (a, b, c)
        else:
            # No real texCoord triple exists for this (untextured) render
            # pass - just consume the bytes correctly; leave `result`
            # without an entry for this face so attach_render_pass_data's
            # existing "no entry = untextured" convention applies.
            o2 = read_off + 4
        read_off = o2
    return result


def decode_model(data, section_root_children, form_mesh_map, all_offsets_sorted=None, section_end=None):
    model_section = find_one(section_root_children, T_MODEL_SECTION)
    passes = []
    if not model_section:
        return passes
    model = find_one(model_section["children"], T_MODEL)
    if not model:
        return passes
    rp_section = find_one(model["children"], T_RENDER_PASS_SECTION)
    rp_nodes = rp_section["children"] if rp_section else model["children"]
    for rp in rp_nodes:
        if rp["tag"] != T_RENDER_PASS:
            continue
        off = rp["data_offset"]
        # DEVIATION from the AoM reference's "(both 1-based)" assumption:
        # on Engine's files this is a 0-based index into the FormMesh array
        # (see decode_form_mesh_map) - confirmed via the 8/8 triangle-count
        # cross-check above. material_index below IS genuinely 1-based
        # (matches decode_materials' own -1 convention).
        form_mesh_index, off = r_i32(data, off)
        material_index, off = r_i32(data, off)
        mesh_index = (
            form_mesh_map[form_mesh_index]
            if 0 <= form_mesh_index < len(form_mesh_map)
            else None
        )
        passes.append(
            {
                "form_mesh_index": form_mesh_index,
                "mesh_index": mesh_index,
                "material_index_1based": material_index,
                "uv_face_indices": decode_render_pass_triangles(data, rp, all_offsets_sorted, section_end),
            }
        )
    return passes


def attach_render_pass_data(meshes, materials, render_passes):
    """Post-pass linking MeshSection meshes to ModelSection render passes -
    the two live in unrelated subtrees, so this can't happen inside
    decode_mesh/decode_model themselves. For each resolved render pass,
    stamps the target mesh's material_index/material_name and, per face,
    'texture_indices' (the real per-corner UV index triple - see
    decode_render_pass_triangles). A mesh with no matching render pass (or
    a face with no entry in uv_face_indices) is left without
    texture_indices - callers must treat that as "untextured", not error."""
    for rp in render_passes:
        mi = rp["mesh_index"]
        if mi is None or not (0 <= mi < len(meshes)):
            continue
        mesh = meshes[mi]
        mat_idx = rp["material_index_1based"] - 1 if rp["material_index_1based"] > 0 else None
        if mat_idx is not None and 0 <= mat_idx < len(materials):
            mesh["material_index"] = mat_idx
            mesh["material_name"] = materials[mat_idx]["name"]
        for face_idx, uv_idx in rp["uv_face_indices"].items():
            if 0 <= face_idx < len(mesh["faces"]):
                mesh["faces"][face_idx]["texture_indices"] = list(uv_idx)


def attach_mesh_bone_bindings(meshes, form_mesh_map, bone_bindings):
    """Post-pass stamping each mesh's `bone_index_map` (see
    decode_form_mesh_bone_bindings) via the same FormMesh-position ->
    Mesh-index resolution used for render passes (decode_form_mesh_map).
    Skinning code MUST remap MeshWeights' per-vertex `bone_indices`
    through `mesh["bone_index_map"]` (local -> global skeleton bone
    index) before using them - they are NOT direct skeleton indices. A
    mesh with no resolved binding list is left without `bone_index_map`
    (callers should then treat its weights as unresolvable, not silently
    assume a direct/identity mapping - see the wrong-skinning bug this
    fixed, 2026-08-23)."""
    for fm_idx, mesh_idx in enumerate(form_mesh_map):
        if mesh_idx is None or not (0 <= mesh_idx < len(meshes)):
            continue
        if fm_idx < len(bone_bindings) and bone_bindings[fm_idx]:
            meshes[mesh_idx]["bone_index_map"] = bone_bindings[fm_idx]


# --- Mesh visual export (OBJ + rendered PNG) -----------------------------------
# Turns the decoded vertex/normal/UV/triangle data (see decode_mesh above)
# into an actual picture, per direct instruction (2026-08-23): a JSON dump
# of numbers doesn't let anyone SEE what's in the file. Two outputs:
#   - Wavefront .obj: exact, opens in any real 3D tool (Blender etc.).
#   - a rendered .png: a self-contained preview so you don't need a 3D tool
#     just to see the mesh - a from-scratch software rasterizer (orthographic
#     front view, per-triangle Lambertian shading from the mesh's own
#     normals, numpy-vectorized z-buffer). Untextured (grey) - see
#     container documentation for the separate, still-open question of decoding
#     the embedded Bink pixel data; this is geometry-only.

def _safe_filename(name, fallback):
    safe = "".join(c if c.isalnum() or c in "-_." else "_" for c in (name or "")).strip("_")
    return safe or fallback


def _safe_mtl_name(name, idx):
    """OBJ/MTL material-name token: whitespace-free and, critically, '#'-free
    - '#' starts a comment in both formats, so an unsanitized name like the
    real 'Material #10' would make 'newmtl Material #10' parse as name
    'Material' with '#10' silently dropped, breaking every usemtl match. The
    same substitution rule as _safe_filename keeps this readable and
    filesystem-safe too (not required for MTL, but harmless). Caller passes
    the same (name, idx) pair on both the `newmtl` side (export_mtl) and the
    `usemtl` side (_mesh_obj_lines) so the two always agree."""
    return _safe_filename(name, f"material_{idx if idx is not None else 0}")


def _mesh_obj_lines(m, mi, v_offset=1, vt_offset=1, vn_offset=1, use_mtl=False):
    """One mesh's `o`/`v`/`vn`/`vt`/`usemtl`/`f` lines, index bases starting
    at v_offset/vt_offset/vn_offset (OBJ indices are file-global and
    1-based, so a multi-mesh file must pass running per-array offsets; a
    standalone per-mesh file just passes 1/1/1).

    Uses the REAL per-face-corner position/normal/texture-coordinate
    indices (`faces[i]["indices"]`/`["normal_indices"]`/
    `["texture_indices"]` - see decode_mesh/attach_render_pass_data), NOT a
    shared-index shortcut: on Engine's files these three are genuinely
    different-sized, independently-indexed arrays (confirmed via
    GRN_assets/ZOMBIE.grn's zombie_body: 731 vertices, 741 normals, 1278
    UV entries, all referenced by their own index per triangle corner -
    see docs/grn-node-format.md "Texture coordinates / RenderPassTriangles").
    A mesh whose faces have no `texture_indices` (no matching RenderPass
    found) falls back to `v//vn` (no `vt`) rather than guessing indices."""
    lines = []
    name = m["name"] or f"mesh_{mi}"
    lines.append(f"o {name}")
    for v in m["vertices"]:
        lines.append(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f}")
    for n in m["normals"]:
        lines.append(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}")
    for uv in m["uvs"]:
        # OBJ's V=0 is the bottom row; flipping V here was needed to match
        # the decoded texture's orientation in a 3D viewer (observed, not
        # independently proven from file bytes alone - see container documentation).
        lines.append(f"vt {uv[0]:.6f} {1.0 - uv[1]:.6f}")
    if use_mtl and m.get("material_name"):
        lines.append(f"usemtl {_safe_mtl_name(m['material_name'], m.get('material_index'))}")
    has_uv = len(m["uvs"]) > 0
    for f in m["faces"]:
        idx = f["indices"]
        nidx = f["normal_indices"]
        tidx = f.get("texture_indices")

        def tok(k):
            vi = v_offset + idx[k]
            ni = vn_offset + nidx[k]
            if has_uv and tidx:
                ti = vt_offset + tidx[k]
                return f"{vi}/{ti}/{ni}"
            return f"{vi}//{ni}"

        lines.append(f"f {tok(0)} {tok(1)} {tok(2)}")
    return lines


def export_obj(meshes, out_path, mtl_name=None):
    """Writes every mesh's own local-space vertices/normals/UVs/faces as one
    Wavefront .obj (one 'o' group per mesh, so a 3D tool can toggle them).
    Pass mtl_name (just the .mtl file's own name, written alongside
    out_path) to emit a real `mtllib`/`usemtl` pair - see export_mtl."""
    lines = ["# generated by tools/grn_unpack.py --obj"]
    if mtl_name:
        lines.append(f"mtllib {mtl_name}")
    v_offset = vt_offset = vn_offset = 1  # OBJ indices are 1-based, file-global
    for mi, m in enumerate(meshes):
        lines.extend(_mesh_obj_lines(m, mi, v_offset, vt_offset, vn_offset, use_mtl=bool(mtl_name)))
        v_offset += len(m["vertices"])
        vt_offset += len(m["uvs"])
        vn_offset += len(m["normals"])
    Path(out_path).write_text("\n".join(lines) + "\n", encoding="utf-8")


def export_obj_per_mesh(meshes, out_dir, mtl_name=None):
    """Same geometry as export_obj, but one standalone .obj file per mesh in
    out_dir - for "dump every single mesh separately" (each file openable
    on its own, without a multi-object scene). All files share the same
    mtl_name (a single materials.mtl co-located in out_dir - see
    export_mtl) since they're written into the same directory."""
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    written = []
    for mi, m in enumerate(meshes):
        fname = f"{mi:02d}_{_safe_filename(m['name'], 'mesh')}.obj"
        path = out_dir / fname
        lines = [f"# generated by tools/grn_unpack.py --obj-dir  (mesh {mi})"]
        if mtl_name:
            lines.append(f"mtllib {mtl_name}")
        lines.extend(_mesh_obj_lines(m, mi, 1, 1, 1, use_mtl=bool(mtl_name)))
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        written.append(path)
    return written


def export_mtl(meshes, materials, textures, texture_dir, mtl_path, texture_format="tga"):
    """Writes a Wavefront .mtl with one `newmtl` per Material actually used
    by `meshes` (via each mesh's material_index, set by
    attach_render_pass_data), with `map_Kd` pointing at the matching
    extracted texture file - filename convention
    (`_safe_filename(texture_name)`.`texture_format`) MUST match
    extract_textures' own, since this does not require textures to already
    be on disk (just references where they will be / are). texture_dir is
    written relative to mtl_path's own directory so the .mtl + texture
    files stay relocatable together; falls back to an absolute path if
    they're on different drives (os.path.relpath raises ValueError)."""
    mtl_path = Path(mtl_path)
    texture_dir = Path(texture_dir)
    try:
        rel_tex_dir = os.path.relpath(texture_dir, mtl_path.parent)
    except ValueError:
        rel_tex_dir = str(texture_dir)
    rel_tex_dir = rel_tex_dir.replace("\\", "/")

    lines = ["# generated by tools/grn_unpack.py --extract-textures + --obj/--obj-dir"]
    seen = set()
    for m in meshes:
        mat_idx = m.get("material_index")
        if mat_idx is None or mat_idx in seen or not (0 <= mat_idx < len(materials)):
            continue
        seen.add(mat_idx)
        mat = materials[mat_idx]
        # Ka/Kd/Ks/Ns/d/illum are filled with inert defaults (opaque,
        # unlit-diffuse-only) purely for viewer compatibility - several
        # real-world OBJ/MTL parsers treat a material missing these as
        # malformed and skip texturing entirely, even though only Kd/map_Kd
        # carry real information here.
        lines.append(f"newmtl {_safe_mtl_name(mat['name'], mat_idx)}")
        lines.append("Ka 1.000 1.000 1.000")
        lines.append("Kd 1.000 1.000 1.000")
        lines.append("Ks 0.000 0.000 0.000")
        lines.append("Ns 10.000")
        lines.append("d 1.000")
        lines.append("illum 1")
        tex_idx = mat.get("diffuse_texture_index")
        if tex_idx is not None and 0 <= tex_idx < len(textures):
            tex_name = textures[tex_idx]["name"]
            tex_file = f"{_safe_filename(tex_name, f'texture_{tex_idx:02d}')}.{texture_format}"
            lines.append(f"map_Kd {rel_tex_dir}/{tex_file}")
            # Real per-pixel alpha now lives in the diffuse texture itself
            # (see container documentation "SOLVED (v5)") - some OBJ/MTL viewers
            # infer cutout transparency from a PNG's alpha channel in
            # map_Kd automatically, but many do NOT and need an explicit
            # map_d (dissolve map) pointing at the same image before they'll
            # apply it. Harmless duplication when unused, and .tga is not
            # exempt either - not every viewer treats its 32bpp alpha as
            # transparency without this.
            lines.append(f"map_d {rel_tex_dir}/{tex_file}")
        lines.append("")
    mtl_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return mtl_path


def render_meshes_png(meshes, out_path, width=1000, height=1000):
    """Renders all meshes together (combined model) as a single flat-shaded
    orthographic front-view PNG. Returns True if something was rendered,
    False if there was no geometry (e.g. an animation-only .grn - see
    AGENTS.md "Hard Rules": ZOMB_*.grn files carry no mesh of their own)."""
    try:
        import numpy as np
        from PIL import Image
    except ImportError as exc:
        raise RuntimeError(
            "rendering needs numpy + Pillow (pip install numpy Pillow)"
        ) from exc

    all_verts = []
    all_tris = []  # (i0, i1, i2) into all_verts
    for m in meshes:
        base = len(all_verts)
        all_verts.extend(m["vertices"])
        for f in m["faces"]:
            i0, i1, i2 = f["indices"]
            if max(i0, i1, i2) < len(m["vertices"]):
                all_tris.append((base + i0, base + i1, base + i2))

    if not all_verts or not all_tris:
        return False

    V = np.array(all_verts, dtype=np.float64)  # columns: X, Y(depth), Z(up)
    T = np.array(all_tris, dtype=np.int64)

    min_x, min_y, min_z = V.min(axis=0)
    max_x, max_y, max_z = V.max(axis=0)
    span_x = max(max_x - min_x, 1e-6)
    span_z = max(max_z - min_z, 1e-6)
    scale = 0.86 * min(width / span_x, height / span_z)
    cx, cz = (min_x + max_x) / 2, (min_z + max_z) / 2

    screen_x = width / 2 + (V[:, 0] - cx) * scale
    screen_y = height / 2 - (V[:, 2] - cz) * scale
    depth = V[:, 1]  # world Y as depth; smaller = closer (arbitrary but consistent)

    p0 = np.stack([screen_x[T[:, 0]], screen_y[T[:, 0]], depth[T[:, 0]]], axis=1)
    p1 = np.stack([screen_x[T[:, 1]], screen_y[T[:, 1]], depth[T[:, 1]]], axis=1)
    p2 = np.stack([screen_x[T[:, 2]], screen_y[T[:, 2]], depth[T[:, 2]]], axis=1)

    # per-triangle face normal (world space) for flat Lambertian shading
    wv0 = V[T[:, 0]]
    e1 = V[T[:, 1]] - wv0
    e2 = V[T[:, 2]] - wv0
    fn = np.cross(e1, e2)
    fn_len = np.linalg.norm(fn, axis=1)
    fn_len[fn_len == 0] = 1.0
    fn = fn / fn_len[:, None]
    light = np.array([0.35, -0.55, 0.75])
    light = light / np.linalg.norm(light)
    ndotl = np.abs(fn @ light)
    brightness = np.clip(0.30 + 0.70 * ndotl, 0.12, 1.0)
    base_color = np.array([150.0, 165.0, 185.0])  # neutral cool grey (untextured)
    tri_color = np.clip(base_color[None, :] * brightness[:, None], 0, 255)

    depth_buf = np.full((height, width), np.inf, dtype=np.float64)
    color_buf = np.full((height, width, 3), 30, dtype=np.uint8)  # dark bg

    for k in range(T.shape[0]):
        x0, y0, z0 = p0[k]
        x1, y1, z1 = p1[k]
        x2, y2, z2 = p2[k]
        min_px = max(int(np.floor(min(x0, x1, x2))), 0)
        max_px = min(int(np.ceil(max(x0, x1, x2))), width - 1)
        min_py = max(int(np.floor(min(y0, y1, y2))), 0)
        max_py = min(int(np.ceil(max(y0, y1, y2))), height - 1)
        if min_px > max_px or min_py > max_py:
            continue
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if area == 0:
            continue
        xs = np.arange(min_px, max_px + 1) + 0.5
        ys = np.arange(min_py, max_py + 1) + 0.5
        gx, gy = np.meshgrid(xs, ys)
        w0 = (x1 - gx) * (y2 - gy) - (x2 - gx) * (y1 - gy)
        w1 = (x2 - gx) * (y0 - gy) - (x0 - gx) * (y2 - gy)
        w2 = (x0 - gx) * (y1 - gy) - (x1 - gx) * (y0 - gy)
        if area > 0:
            mask = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
        else:
            mask = (w0 <= 0) & (w1 <= 0) & (w2 <= 0)
        if not mask.any():
            continue
        b0, b1, b2 = w0 / area, w1 / area, w2 / area
        tri_depth = b0 * z0 + b1 * z1 + b2 * z2
        region = depth_buf[min_py: max_py + 1, min_px: max_px + 1]
        closer = mask & (tri_depth < region)
        if not closer.any():
            continue
        region[closer] = tri_depth[closer]
        color_region = color_buf[min_py: max_py + 1, min_px: max_px + 1]
        color_region[closer] = tri_color[k].astype(np.uint8)

    Image.fromarray(color_buf, mode="RGB").save(out_path)
    return True


# --- Texture pixel extraction (Bink Video decode via granny.dll) ---------------
# Implements the recipe confirmed in container documentation "SOLVED (v4)": the
# embedded "BIKi" blob in TextureMapImage is a single Bink VIDEO frame, not
# BinkTC, and granny.dll's own internal (unexported) Bink video functions
# decode it correctly with BinkBlitFormat=4. Needs the 32-bit granny.dll
# loaded in-process via ctypes - this whole section is a no-op unless
# --extract-textures is passed, so importing/running the rest of this module
# under 64-bit Python (e.g. for --json/--obj/--png) is unaffected.

BINK_FN_OFFSETS = {
    # Decode entry point offsets.
    "Bink_Open": 0x43F20,
    "Bink_ProcessFrame": 0x45620,
    "Bink_CopyToBuffer": 0x45070,
    "BinkDecoder_DestroyContext": 0x45B50,
}
BINK_OPEN_FLAGS = 0x7C184000  # Memory stream flags
BINK_COPY_FLAGS = 6 | 0x80000000  # Blit format flags



def load_granny_bink_functions(dll_path):
    """Helper for decoding compressed texture images."""
    import ctypes

    if struct.calcsize("P") != 4:
        raise RuntimeError(
            "granny.dll is 32-bit (PE i386); re-run under a 32-bit Python "
            "interpreter, e.g.: py -3.14-32 tools/grn_unpack.py ..."
        )
    dll = ctypes.WinDLL(str(dll_path))
    base = dll._handle

    def fn(name, restype, argtypes):
        addr = base + BINK_FN_OFFSETS[name]
        return ctypes.WINFUNCTYPE(restype, *argtypes)(addr)

    return {
        "open": fn("Bink_Open", ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_uint32]),
        "process_frame": fn("Bink_ProcessFrame", ctypes.c_int32, [ctypes.c_void_p]),
        "copy_to_buffer": fn(
            "Bink_CopyToBuffer", ctypes.c_int32,
            [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int32,
             ctypes.c_int32, ctypes.c_int32, ctypes.c_uint32],
        ),
        "destroy": fn("BinkDecoder_DestroyContext", None, [ctypes.c_void_p]),
    }


def decode_bink_texture_rgba(bink_fns, file_data, source_file_offset, width, height):
    """Runs the confirmed 4-call recipe and returns width*height*4 raw RGBA8888
    bytes with REAL alpha (see container documentation "SOLVED (v5)"): the alpha
    channel is genuinely decoded by Bink when asked for (BINK_OPEN_FLAGS'
    0x100000 bit), not synthesized - e.g. GRN_assets/ZOMBIE.grn's texture
    decodes a real cutout mask matching the hair-strand and grass-texture
    regions. Do NOT force this to a constant value - v4 did that based on
    an incomplete flag combination that never asked Bink for alpha in the
    first place."""
    import ctypes

    src_bytes = file_data[source_file_offset:]
    src_buf = (ctypes.c_char * len(src_bytes)).from_buffer_copy(src_bytes)

    ctx = bink_fns["open"](ctypes.cast(src_buf, ctypes.c_void_p), BINK_OPEN_FLAGS)
    if not ctx:
        raise RuntimeError(f"Bink_Open returned NULL at file offset {source_file_offset}")
    try:
        if bink_fns["process_frame"](ctx) != 0:
            raise RuntimeError("Bink_ProcessFrame returned non-zero")
        out = (ctypes.c_uint8 * (width * height * 4))()
        r = bink_fns["copy_to_buffer"](
            ctx, ctypes.cast(out, ctypes.c_void_p), width * 4, height, 0, 0, BINK_COPY_FLAGS
        )
        if r != 0:
            raise RuntimeError("Bink_CopyToBuffer returned non-zero")
        raw = bytearray(out)
    finally:
        bink_fns["destroy"](ctx)

    return bytes(raw)


def _write_tga(pixel_bytes, width, height, out_path, swap_rb):
    """Writes an uncompressed 32bpp truecolor .tga (type 2) - no
    third-party dependency, and matches the original asset format (Engine's
    exporter names these e.g. ZOMBIE_BODY.TGA per its own DataExtension
    FileName strings). `pixel_bytes` is width*height*4 bytes, top-down;
    `swap_rb` selects whether the input is R,G,B,A (swapped to TGA's native
    B,G,R,A on write) or already B,G,R,A (copied through unchanged).

    FIXED (was wrong): the descriptor byte previously set image-origin bits
    to "top-left" (0x20) while leaving the alpha-depth bits at 0 - an
    internally inconsistent header for a 32bpp image (spec expects 8 there)
    that some strict readers reject outright. Rewritten to the maximally
    compatible convention instead of relying on a reader honoring the
    origin flag at all: physically flip rows so the file is genuinely
    bottom-up (origin bits left at their default 0 = bottom-left) with
    descriptor 0x08 (0 origin bits + 8 alpha-depth bits, correct for
    32bpp) - the form basically every TGA reader, however minimal,
    understands."""
    header = struct.pack(
        "<BBBHHBHHHHBB",
        0, 0, 2,          # ID length, no color map, image type 2 = uncompressed truecolor
        0, 0, 0,          # color map spec (unused)
        0, 0, width, height, 32, 0x08,  # X/Y origin, W, H, bpp, descriptor (bottom-left origin, 8 alpha bits)
    )
    stride = width * 4
    pixels = bytearray(len(pixel_bytes))
    for y in range(height):
        row = pixel_bytes[y * stride:(y + 1) * stride]
        dst_off = (height - 1 - y) * stride  # bottom-up: last source row written first
        if swap_rb:
            pixels[dst_off:dst_off + stride:4] = row[2::4]  # B
            pixels[dst_off + 1:dst_off + stride:4] = row[1::4]  # G
            pixels[dst_off + 2:dst_off + stride:4] = row[0::4]  # R
            pixels[dst_off + 3:dst_off + stride:4] = row[3::4]  # A
        else:
            pixels[dst_off:dst_off + stride] = row
    Path(out_path).write_bytes(header + bytes(pixels))


def write_tga_rgba(rgba_bytes, width, height, out_path):
    """rgba_bytes is R,G,B,A order (e.g. Bink_CopyToBuffer's output) -
    swapped to TGA's native B,G,R,A on write."""
    _write_tga(rgba_bytes, width, height, out_path, swap_rb=True)


def write_tga_bgra(bgra_bytes, width, height, out_path):
    """bgra_bytes is already B,G,R,A order (the raw-pixel-format embedded
    blobs, see decode_textures) - TGA's own native on-disk order, so no
    channel swap is needed, only the row flip to bottom-up."""
    _write_tga(bgra_bytes, width, height, out_path, swap_rb=False)


def _save_extracted_image(pixel_bytes, width, height, out_path, image_format, channel_order):
    """channel_order is "rgba" or "bgra", describing pixel_bytes' layout."""
    if image_format == "tga":
        if channel_order == "rgba":
            write_tga_rgba(pixel_bytes, width, height, out_path)
        else:
            write_tga_bgra(pixel_bytes, width, height, out_path)
    else:
        from PIL import Image
        if channel_order == "bgra":
            arr = bytearray(pixel_bytes)
            arr[0::4], arr[2::4] = bytes(arr[2::4]), bytes(arr[0::4])
            pixel_bytes = bytes(arr)
        Image.frombytes("RGBA", (width, height), pixel_bytes).save(out_path)


def _index_external_textures(textures_dir):
    """Builds a {basename_stem_lowercase: Path} index once, for O(1)
    lookups of a recorded `file_name`'s basename against an external Engine
    Gold texture corpus (see container documentation - format-7 and similar
    textures have no embedded pixel data and are resolved by the game at
    this same basename, matching the AoM TextureManager reference)."""
    idx = {}
    textures_dir = Path(textures_dir)
    if not textures_dir.is_dir():
        return idx
    for p in textures_dir.rglob("*"):
        if p.is_file():
            idx.setdefault(p.stem.lower(), p)
    return idx


def extract_textures(grn_path, result, dll_path, out_dir, image_format="tga", textures_dir=None):
    """Saves one real image file per decoded texture into out_dir, via
    whichever path applies:
      - embedded Bink blob (format codes 2/3/4/5) -> decode through
        granny.dll's own Bink routines (needs `dll_path`, 32-bit process).
      - embedded raw pixel blob (format codes 0/1/6) -> read directly, no
        codec needed.
      - no embedded data at all (format 7 and similar, the common case) ->
        if `textures_dir` is given, resolved externally by basename against
        that Engine Gold texture corpus (see container documentation); otherwise
        skipped.
    Returns a list of (texture_name, out_path) for what was written, and
    prints a stderr line per texture that was skipped or failed so partial
    extraction is never silent."""
    bink_fns = None  # loaded lazily - only needed if a Bink texture shows up
    file_data = Path(grn_path).read_bytes()
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    external_index = None  # lazily built - only needed if an unembedded texture shows up

    written = []
    for sec in result.get("sections", []):
        for tex_idx, tex in enumerate(sec.get("textures", [])):
            pix = tex.get("embedded_pixel_data")
            embedded_format = pix.get("embedded_format") if pix else None
            # fallback name must match export_mtl's own (0-based, per-section
            # texture-list index) so a .mtl's map_Kd resolves to what this
            # actually writes.
            safe_name = _safe_filename(tex["name"], f"texture_{tex_idx:02d}")

            if embedded_format == "Bink Image (BIKi)":
                if bink_fns is None:
                    bink_fns = load_granny_bink_functions(dll_path)
                try:
                    rgba = decode_bink_texture_rgba(
                        bink_fns, file_data, pix["bink_source_file_offset"],
                        tex["width"], tex["height"],
                    )
                except RuntimeError as exc:
                    print(f"  FAILED texture {tex['name']!r}: {exc}", file=sys.stderr)
                    continue
                ext = "tga" if image_format == "tga" else "png"
                out_path = out_dir / f"{safe_name}.{ext}"
                _save_extracted_image(rgba, tex["width"], tex["height"], out_path, image_format, "rgba")
                written.append((tex["name"], out_path))
                continue

            if embedded_format and embedded_format.startswith("raw pixels"):
                bpp = pix["bpp"]
                raw_off = pix["raw_source_file_offset"]
                span = pix["blob_span_bytes"]
                raw = file_data[raw_off: raw_off + span]
                if bpp == 3:
                    # pad B,G,R -> B,G,R,A (opaque) so the 32bpp writer path
                    # can be reused uniformly instead of a separate 24bpp one.
                    n = len(raw) // 3
                    padded = bytearray(n * 4)
                    padded[0::4] = raw[0::3]
                    padded[1::4] = raw[1::3]
                    padded[2::4] = raw[2::3]
                    padded[3::4] = b"\xff" * n
                    raw = bytes(padded)
                ext = "tga" if image_format == "tga" else "png"
                out_path = out_dir / f"{safe_name}.{ext}"
                _save_extracted_image(raw, tex["width"], tex["height"], out_path, image_format, "bgra")
                written.append((tex["name"], out_path))
                continue

            # External texture lookup from specified textures directory.
            if textures_dir and tex.get("file_name"):
                if external_index is None:
                    external_index = _index_external_textures(textures_dir)
                stem = Path(tex["file_name"].replace("\\", "/")).stem.lower()
                found = external_index.get(stem)
                if found:
                    # Normalize external texture format.
                    ext = "tga" if image_format == "tga" else "png"
                    dest = out_dir / f"{safe_name}.{ext}"
                    try:
                        from PIL import Image
                        with Image.open(found) as src_img:
                            src_img.convert("RGBA").save(dest)
                    except Exception:
                        dest = out_dir / f"{safe_name}{found.suffix.lower()}"
                        shutil.copyfile(found, dest)
                    written.append((tex["name"], dest))
                    print(f"  resolved {tex['name']!r} externally: {found}", file=sys.stderr)
                    continue
                print(
                    f"  skip texture {tex['name']!r}: no embedded data, and "
                    f"{Path(tex['file_name']).name!r} not found under {textures_dir}",
                    file=sys.stderr,
                )
                continue

            reason = "no embedded pixel data"
            if pix:
                reason += f" (format code {pix.get('format_code')})"
            print(f"  skip texture {tex['name']!r}: {reason} - pass --textures-dir to "
                  "resolve externally", file=sys.stderr)
    return written


# --- top-level unpack ------------------------------------------------------------

def unpack(path: Path) -> dict:
    container = grn_dump.dump(path)
    data = path.read_bytes()
    if "error" in container:
        return container

    result = {"file": container["file"], "size": container["size"], "sections": []}

    for sec in container["sections"]:
        sec_data = data[sec["offset"]: sec["offset"] + sec["span"]]
        roots = build_tree(sec["chunks"])
        entry = {"index": sec["index"], "tag": sec["tag"], "tag_name": sec["tag_name"]}

        if sec["tag"] == hex(T_STANDARD_FRAME_DIR):
            strings = []
            st = find_one(roots, T_STRING_TABLE)
            if st:
                strings = decode_string_table(sec_data, st)
            data_extensions = decode_data_extensions(sec_data, roots, strings)
            all_offsets = sorted(c["data_offset"] for c in sec["chunks"])
            entry["strings"] = strings
            entry["data_extensions"] = data_extensions
            entry["bones"] = decode_bones(
                sec_data, roots, data_extensions, all_offsets, len(sec_data)
            )
            entry["meshes"] = decode_meshes(
                sec_data, roots, data_extensions, all_offsets, len(sec_data)
            )
            entry["textures"] = decode_textures(
                sec_data, roots, data_extensions, all_offsets, len(sec_data),
                section_file_offset=sec["offset"],
            )
            entry["materials"] = decode_materials(sec_data, roots, data_extensions)
            form_mesh_map = decode_form_mesh_map(sec_data, roots)
            entry["render_passes"] = decode_model(
                sec_data, roots, form_mesh_map, all_offsets, len(sec_data)
            )
            attach_render_pass_data(entry["meshes"], entry["materials"], entry["render_passes"])
            bone_bindings = decode_form_mesh_bone_bindings(sec_data, roots)
            attach_mesh_bone_bindings(entry["meshes"], form_mesh_map, bone_bindings)
            transform_channels = decode_transform_channels(sec_data, roots)
            entry["animation"] = decode_animation(
                sec_data, roots, data_extensions, transform_channels, all_offsets, len(sec_data)
            )
        else:
            entry["root_tags"] = [hex(r["tag"]) for r in roots]

        result["sections"].append(entry)

    return result


def print_summary(result: dict) -> None:
    print(f"{result['file']}  ({result['size']} bytes)")
    if "error" in result:
        print(f"  ERROR: {result['error']}")
        return
    for sec in result["sections"]:
        print(f"\n  section[{sec['index']}] {sec['tag_name']}")
        if "strings" not in sec:
            print(f"    root tags: {sec.get('root_tags')}")
            continue
        print(f"    strings: {len(sec['strings'])}")
        print(f"    data_extensions (named objects): {len(sec['data_extensions'])}")
        print(f"    bones: {len(sec['bones'])}")
        for b in sec["bones"][:5]:
            print(f"      {b['name']!r} parent={b['parent_index']} pos={b['position']}")
        if len(sec["bones"]) > 5:
            print(f"      ... ({len(sec['bones']) - 5} more)")
        print(f"    meshes: {len(sec['meshes'])}")
        for m in sec["meshes"]:
            print(
                f"      {m['name']!r} vertices={m['vertex_count']} "
                f"triangles={m['triangle_count']} "
                f"weighted={'yes' if m['weights'] else 'no'} "
                f"bones={m['bone_count']} "
                f"material={m['material_name']!r} "
                f"uvs={len(m['uvs'])}"
            )
        print(f"    textures: {len(sec['textures'])}")
        for t in sec["textures"]:
            pix = t["embedded_pixel_data"]
            pix_desc = (
                f"{pix['embedded_format']} ({pix['blob_span_bytes']} bytes)"
                if pix
                else "no embedded data found"
            )
            print(
                f"      {t['name']!r} file={t['file_name']!r} "
                f"{t['width']}x{t['height']} pixels={pix_desc}"
            )
        print(f"    materials: {len(sec['materials'])}")
        for mat in sec["materials"]:
            print(f"      {mat['name']!r} diffuse_texture_index={mat['diffuse_texture_index']}")
        print(f"    render_passes: {len(sec['render_passes'])}")
        anim = sec.get("animation")
        if anim is None:
            print("    animation: none")
        else:
            print(f"    animation: duration={anim['duration']:.4f}s tracks={len(anim['tracks'])}")
            for t in anim["tracks"][:5]:
                if t["format"] == "split":
                    counts = (
                        f"pos={len(t['translation_times'])} "
                        f"rot={len(t['rotation_times'])} "
                        f"scale={len(t['scale_shear_times'])}"
                    )
                else:
                    counts = f"frames={len(t['times'])}"
                print(f"      {t['bone_name']!r} format={t['format']} {counts}")
            if len(anim["tracks"]) > 5:
                print(f"      ... ({len(anim['tracks']) - 5} more)")


def all_mesh_section(result: dict) -> dict:
    for sec in result.get("sections", []):
        if "meshes" in sec:
            return sec
    return {}


def all_meshes(result: dict):
    return all_mesh_section(result).get("meshes", [])


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("grn_file", type=Path)
    ap.add_argument("--json", action="store_true", help="emit full JSON instead of a summary")
    ap.add_argument(
        "--obj",
        type=Path,
        help="also export mesh geometry as a Wavefront .obj. Combine with "
        "--extract-textures to also get a real textured .mtl alongside it",
    )
    ap.add_argument(
        "--png",
        type=Path,
        help="also render a flat-shaded orthographic preview PNG of the mesh "
        "(needs numpy + Pillow: pip install numpy Pillow)",
    )
    ap.add_argument(
        "--obj-dir",
        type=Path,
        help="also export each mesh as its own standalone .obj file into this "
        "directory (one file per mesh, instead of --obj's single combined file). "
        "Combine with --extract-textures for a real textured materials.mtl",
    )
    ap.add_argument(
        "--extract-textures",
        type=Path,
        metavar="OUT_DIR",
        help="decode embedded Bink-video texture pixels to real image files in "
        "OUT_DIR (see container documentation 'SOLVED (v4)'). Needs granny.dll loaded "
        "in-process via ctypes - requires a 32-bit Python interpreter "
        "(py -3.14-32) and --dll pointing at the real granny.dll.",
    )
    ap.add_argument(
        "--dll",
        type=Path,
        default=Path(__file__).resolve().parents[1] / "granny.dll",
        help="path to granny.dll, for --extract-textures (default: repo-root granny.dll)",
    )
    ap.add_argument(
        "--texture-format",
        choices=["tga", "png"],
        default="tga",
        help="image format for --extract-textures (default: tga, matches the "
        "original exported assets; png needs Pillow)",
    )
    ap.add_argument(
        "--textures-dir",
        type=Path,
        default=(Path(os.environ["GRANNY_TEXTURES_DIR"])
                 if os.environ.get("GRANNY_TEXTURES_DIR") else None),
        help="root of an external Engine Gold texture corpus (searched recursively, "
        "basename match, case-insensitive) to resolve textures with no embedded pixel "
        "data (format code 7 and similar - the common case, see container documentation). "
        "Falls back to the GRANNY_TEXTURES_DIR environment variable if unset; textures "
        "with no embedded data are silently skipped if neither is given.",
    )
    args = ap.parse_args()

    if not args.grn_file.exists():
        print(f"no such file: {args.grn_file}", file=sys.stderr)
        return 1

    result = unpack(args.grn_file)
    if args.json:
        print(json.dumps(result, indent=1))
    else:
        print_summary(result)

    mesh_sec = all_mesh_section(result)
    meshes = mesh_sec.get("meshes", [])
    materials = mesh_sec.get("materials", [])
    textures = mesh_sec.get("textures", [])

    # Extraction runs first (if requested) so --obj/--obj-dir below can emit
    # a real .mtl pointing at what was just written - one command produces a
    # fully textured scene instead of a separate manual step.
    extracted_textures = None  # None = not requested; [] = requested, nothing written
    if args.extract_textures:
        if not args.dll.exists():
            print(f"no such DLL: {args.dll}", file=sys.stderr)
            return 1
        try:
            extracted_textures = extract_textures(
                args.grn_file, result, args.dll, args.extract_textures, args.texture_format,
                textures_dir=args.textures_dir,
            )
        except RuntimeError as exc:
            print(f"texture extraction failed: {exc}", file=sys.stderr)
            return 1
        for name, path in extracted_textures:
            print(f"wrote {path}  (texture {name!r})", file=sys.stderr)
        if not extracted_textures:
            hint = "" if args.textures_dir else " (pass --textures-dir to also resolve external ones)"
            print(f"no textures extracted (no embedded pixel data found){hint}", file=sys.stderr)

    if args.obj:
        if meshes:
            mtl_name = None
            if extracted_textures and materials:
                mtl_path = args.obj.with_suffix(".mtl")
                export_mtl(
                    meshes, materials, textures, args.extract_textures, mtl_path,
                    args.texture_format,
                )
                mtl_name = mtl_path.name
                print(f"wrote {mtl_path}", file=sys.stderr)
            export_obj(meshes, args.obj, mtl_name=mtl_name)
            print(f"wrote {args.obj} ({len(meshes)} mesh groups)", file=sys.stderr)
        else:
            print(
                f"no meshes in {args.grn_file} (animation-only file?) - .obj not written",
                file=sys.stderr,
            )
    if args.png:
        if not meshes:
            print(
                f"no meshes in {args.grn_file} (animation-only file?) - .png not written",
                file=sys.stderr,
            )
        else:
            try:
                if render_meshes_png(meshes, args.png):
                    print(f"wrote {args.png}", file=sys.stderr)
            except RuntimeError as exc:
                # don't let a missing numpy/Pillow abort --obj-dir/other
                # flags still queued below - same pattern as
                # --extract-textures' own RuntimeError handling.
                print(f"png render failed: {exc}", file=sys.stderr)
    if args.obj_dir:
        if meshes:
            mtl_name = None
            if extracted_textures and materials:
                args.obj_dir.mkdir(parents=True, exist_ok=True)
                mtl_path = args.obj_dir / "materials.mtl"
                export_mtl(
                    meshes, materials, textures, args.extract_textures, mtl_path,
                    args.texture_format,
                )
                mtl_name = mtl_path.name
                print(f"wrote {mtl_path}", file=sys.stderr)
            written = export_obj_per_mesh(meshes, args.obj_dir, mtl_name=mtl_name)
            print(f"wrote {len(written)} .obj files to {args.obj_dir}", file=sys.stderr)
        else:
            print(
                f"no meshes in {args.grn_file} (animation-only file?) - nothing written",
                file=sys.stderr,
            )

    return 0 if "error" not in result else 1


if __name__ == "__main__":
    sys.exit(main())
