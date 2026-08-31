/**
 * @file registry.h
 * @brief Process-global registry tree mapping uint32 keys to values.
 *
 * Clean-room binary search tree with 20-byte node layout. Internal
 * container used for file-handle and session tracking.
 */
#ifndef GRANNY_RUNTIME_REGISTRY_H
#define GRANNY_RUNTIME_REGISTRY_H

#include <granny/internal/layouts.h>

namespace granny {

/**
 * @brief Returns the process-global file registry (file cookie -> session).
 */
granny_registry &FileRegistry();

/**
 * @brief Searches the registry for a node with the given key.
 * @param registry The registry to search.
 * @param key The key to look up.
 * @return Pointer to the found node, or nullptr if absent.
 */
granny_registry_node *RegistryFind(granny_registry &registry, uint32_t key);

/**
 * @brief Inserts a key-value pair into the registry.
 * @param registry The registry to insert into.
 * @param key The key for the new entry.
 * @param value The value to associate with the key.
 * @param out_node Optional output pointer to the newly created node.
 * @return true on success, false if the key already exists or allocation failed.
 */
bool RegistryInsert(granny_registry &registry, uint32_t key, void *value,
                    granny_registry_node **out_node = nullptr);

/**
 * @brief Removes a node by key and optionally returns it.
 * @param registry The registry to remove from.
 * @param key The key of the node to remove.
 * @param out_node Optional output pointer to the removed node (caller owns it).
 * @return true if the node was found and removed, false otherwise.
 */
bool RegistryRemove(granny_registry &registry, uint32_t key,
                    granny_registry_node **out_node = nullptr);

/**
 * @brief Returns the rightmost (maximum) node in the registry.
 * @param registry The registry to query.
 * @return Pointer to the rightmost node, or nullptr if empty.
 */
granny_registry_node *RegistryRightmost(granny_registry &registry);

/**
 * @brief In-order traversal over all nodes in a registry tree.
 */
template <typename Fn>
inline void RegistryForEach(granny_registry_node *node, Fn &&fn) {
  if (node == nullptr) return;
  RegistryForEach(node->Left, fn);
  fn(node);
  RegistryForEach(node->Right, fn);
}

} // namespace granny

#endif /* GRANNY_RUNTIME_REGISTRY_H */
