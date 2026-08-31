/**
 * @file old_model_parser.h
 * @brief Old-format GRN model metadata, type system, bone list, and render binding parser.
 */
#ifndef GRANNY_FORMAT_OLD_MODEL_PARSER_H
#define GRANNY_FORMAT_OLD_MODEL_PARSER_H

#include <cstdint>
#include <vector>
#include <cstring>
#include "old_parse.h"
#include "old_model.h"
#include "file_location.h"

namespace granny {

extern const char *kTypeName;
extern const char *kMemberObjectName;
extern const char *kMemberFileName;
extern const char *kMemberDescription;

/**
 * @brief Generic parser for old-format container chunk streams.
 * @tparam T        Output element structure type.
 * @tparam Fn       Callable parsing function: void(T&, OldStream&).
 * @param stream    Container stream.
 * @param out       Output vector of parsed elements (1-indexed).
 * @param parse_fn  Callback invoked for each sub-chunk entry.
 * @return true on success.
 */
template <typename T, typename Fn>
bool ParseContainer(OldStream &stream, std::vector<T> &out, Fn &&parse_fn) {
  const uint32_t count = OldSubStreamCount(stream);
  if (out.empty()) {
    out.emplace_back();
  } else {
    out.resize(1);
  }
  out.resize(static_cast<size_t>(count) + 1);
  OldStream sub = OldSubStream(stream);
  size_t i = 1;
  while (OldHasMore(sub)) {
    parse_fn(out[i], sub);
    i++;
    OldAdvance(sub);
  }
  return true;
}

/**
 * @brief Parses a member definition chunk (0xCA5E0F01).
 * @param member Output member structure.
 * @param stream Stream at member chunk.
 */
void ParseMember(OldMember &member, OldStream &stream);

/**
 * @brief Parses a type definition chunk (0xCA5E0F00).
 * @param type   Output type structure.
 * @param stream Stream at type chunk.
 */
void ParseType(OldType &type, OldStream &stream);

/**
 * @brief Parses an object definition chunk (0xCA5E0B00).
 * @param object Output object structure.
 * @param stream Stream at object chunk.
 */
void ParseObject(OldObject &object, OldStream &stream);

/**
 * @brief Parses a material entry chunk (0xCA5E0D01).
 * @param entry  Output material entry structure.
 * @param stream Stream at material chunk.
 */
void ParseMaterialEntry(OldMaterialEntry &entry, OldStream &stream);

/**
 * @brief Parses a bone list container chunk (0xCA5E0508).
 * @param list   Output bone list structure.
 * @param stream Stream at bone list chunk.
 */
void ParseBoneList(OldBoneList &list, OldStream &stream);

/**
 * @brief Parses a render binding chunk (0xCA5E0C04).
 * @param binding Output render binding structure.
 * @param stream  Stream at render binding chunk.
 */
void ParseRenderBinding(OldRenderBinding &binding, OldStream &stream);

/**
 * @brief Parses a form sub-object container chunk (0xCA5E0C03).
 * @param sub_entry Output form sub-object structure.
 * @param stream    Stream at form sub-object chunk.
 */
void ParseFormSub(OldFormSub &sub_entry, OldStream &stream);

/**
 * @brief Parses a form container chunk (0xCA5E0C02).
 * @param form   Output form structure.
 * @param stream Stream at form chunk.
 */
void ParseForm(OldForm &form, OldStream &stream);

/**
 * @brief Parses a render pass container chunk (0xCA5E0E02).
 * @param pass   Output render pass structure.
 * @param stream Stream at render pass chunk.
 */
void ParseRenderPass(OldRenderPass &pass, OldStream &stream);

/**
 * @brief Parses a model entry container chunk (0xCA5E0E00).
 * @param entry  Output model entry structure.
 * @param stream Stream at model entry chunk.
 */
void ParseEntry(OldModelEntry &entry, OldStream &stream);

/**
 * @brief Parses the tool coordinate system chunk (0xCA5E1001).
 * @param container Stream at coordinate system container.
 * @param ctx       Old context to store tool matrix/position into.
 */
void ParseToolCoordinateSystem(OldStream &container, OldContext &ctx);

/**
 * @brief Extracts file-info strings (Name, FileName, Description) into @p ctx.
 * @param stream Stream at file info container.
 * @param ctx    Target old context.
 * @return true on success.
 */
bool ParseFileInfo(OldStream &stream, OldContext &ctx);

/**
 * @brief Resolves a member string value from an object's type properties.
 * @param ctx         Context holding strings and types.
 * @param object_id   Target object ID.
 * @param member_name Name of property member.
 * @return Resolved string or nullptr.
 */
const char *ResolveMemberValue(const OldContext &ctx, uint32_t object_id,
                               const char *member_name);

/**
 * @brief Resolves a member string value via type introspection.
 * @param ctx         Context holding strings and types.
 * @param object_id   Target object ID.
 * @param member_name Name of property member.
 * @return Resolved string or nullptr.
 */
const char *ResolveTypeMemberValue(const OldContext &ctx, uint32_t object_id,
                                   const char *member_name);

/**
 * @brief Builds the object and type context from loaded file location sections.
 * @param loc Target file location.
 * @param ctx Output old context.
 * @return true on success.
 */
bool OldBuildObjectContext(FileLocation &loc, OldContext &ctx);

/**
 * @brief Resolves the object name string from an object ID.
 * @param ctx       Parsed context.
 * @param object_id Object ID.
 * @return String pointer or nullptr.
 */
const char *OldResolveObjectName(const OldContext &ctx, uint32_t object_id);

/**
 * @brief Resolves the source filename string from an object ID.
 * @param ctx       Parsed context.
 * @param object_id Object ID.
 * @return String pointer or nullptr.
 */
const char *OldResolveObjectFileName(const OldContext &ctx, uint32_t object_id);

/**
 * @brief Resolves the description string from an object ID.
 * @param ctx       Parsed context.
 * @param object_id Object ID.
 * @return String pointer or nullptr.
 */
const char *OldResolveObjectDescription(const OldContext &ctx, uint32_t object_id);

/**
 * @brief Resolves data extension name string.
 * @param ctx       Parsed context.
 * @param object_id Object ID.
 * @return String pointer or nullptr.
 */
const char *OldResolveDataExtensionName(const OldContext &ctx, uint32_t object_id);

/**
 * @brief Resolves data extension filename string.
 * @param ctx       Parsed context.
 * @param object_id Object ID.
 * @return String pointer or nullptr.
 */
const char *OldResolveDataExtensionFileName(const OldContext &ctx, uint32_t object_id);

/**
 * @brief Resolves data extension description string.
 * @param ctx       Parsed context.
 * @param object_id Object ID.
 * @return String pointer or nullptr.
 */
const char *OldResolveDataExtensionDescription(const OldContext &ctx, uint32_t object_id);

} // namespace granny

#endif // GRANNY_FORMAT_OLD_MODEL_PARSER_H
