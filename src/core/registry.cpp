/**
 * @file registry.cpp
 * @brief Binary search tree registry implementation.
 */
#include "registry.h"

#include <cstdlib>

namespace granny {

namespace {

/**
 * @brief Allocates and initializes a new registry node.
 * @param key Key for the node.
 * @param value Value for the node.
 * @return Pointer to new node, or nullptr on OOM.
 */
granny_registry_node *AllocNode(uint32_t key, void *value) {
  granny_registry_node *node =
      static_cast<granny_registry_node *>(std::malloc(sizeof(granny_registry_node)));
  if (node != nullptr) {
    node->Left = nullptr;
    node->Right = nullptr;
    node->Parent = nullptr;
    node->Key = key;
    node->Value = value;
  }
  return node;
}

/// Process-global file registry instance.
granny_registry g_file_registry;

} // namespace

granny_registry &FileRegistry() { return g_file_registry; }

granny_registry_node *RegistryFind(granny_registry &registry, uint32_t key) {
  granny_registry_node *node = registry.Root;
  while (node != nullptr) {
    if (key == node->Key) {
      return node;
    }
    node = (key < node->Key) ? node->Left : node->Right;
  }
  return nullptr;
}

bool RegistryInsert(granny_registry &registry, uint32_t key, void *value,
                    granny_registry_node **out_node) {
  granny_registry_node *parent = nullptr;
  granny_registry_node **slot = &registry.Root;
  while (*slot != nullptr) {
    parent = *slot;
    if (key == parent->Key) {
      return false;
    }
    slot = (key < parent->Key) ? &parent->Left : &parent->Right;
  }
  granny_registry_node *node = AllocNode(key, value);
  if (node == nullptr) {
    return false;
  }
  node->Parent = parent;
  *slot = node;
  registry.Count += 1;
  if (out_node != nullptr) {
    *out_node = node;
  }
  return true;
}

bool RegistryRemove(granny_registry &registry, uint32_t key,
                    granny_registry_node **out_node) {
  granny_registry_node *node = RegistryFind(registry, key);
  if (node == nullptr) {
    return false;
  }

  granny_registry_node *replacement = nullptr;
  if (node->Left != nullptr && node->Right != nullptr) {
    replacement = node->Right;
    while (replacement->Left != nullptr) {
      replacement = replacement->Left;
    }
    if (replacement->Parent == node) {
      replacement->Parent = node->Parent;
      if (node->Parent != nullptr) {
        if (node->Parent->Left == node) {
          node->Parent->Left = replacement;
        } else {
          node->Parent->Right = replacement;
        }
      } else {
        registry.Root = replacement;
      }
    } else {
      if (replacement->Right != nullptr) {
        replacement->Right->Parent = replacement->Parent;
      }
      replacement->Parent->Left = replacement->Right;
      replacement->Left = node->Left;
      replacement->Right = node->Right;
      replacement->Parent = node->Parent;
      if (node->Left != nullptr) {
        node->Left->Parent = replacement;
      }
      if (node->Right != nullptr) {
        node->Right->Parent = replacement;
      }
      if (node->Parent != nullptr) {
        if (node->Parent->Left == node) {
          node->Parent->Left = replacement;
        } else {
          node->Parent->Right = replacement;
        }
      } else {
        registry.Root = replacement;
      }
    }
  } else {
    replacement = (node->Left != nullptr) ? node->Left : node->Right;
    if (replacement != nullptr) {
      replacement->Parent = node->Parent;
    }
    if (node->Parent != nullptr) {
      if (node->Parent->Left == node) {
        node->Parent->Left = replacement;
      } else {
        node->Parent->Right = replacement;
      }
    } else {
      registry.Root = replacement;
    }
  }

  registry.Count -= 1;
  if (out_node != nullptr) {
    *out_node = node;
  } else {
    std::free(node);
  }
  return true;
}

granny_registry_node *RegistryRightmost(granny_registry &registry) {
  granny_registry_node *node = registry.Root;
  if (node == nullptr) {
    return nullptr;
  }
  while (node->Right != nullptr) {
    node = node->Right;
  }
  return node;
}

} // namespace granny
