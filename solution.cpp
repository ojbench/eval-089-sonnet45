// Copyright (c) 2024 ACM Class, SJTU

namespace sjtu {

class BuddyAllocator {
public:
  /**
   * @brief Construct a new Buddy Allocator object with the given RAM size and
   * minimum block size.
   *
   * @param ram_size Size of the RAM. The address space is 0 ~ ram_size - 1.
   * @param min_block_size Minimum size of a block. The block size is 2^k where
   * k >= min_block_size.
   */
  BuddyAllocator(int ram_size, int min_block_size)
    : ram_size_(ram_size), min_block_size_(min_block_size) {

    // Calculate number of levels
    num_levels_ = 0;
    int size = min_block_size;
    while (size <= ram_size) {
      num_levels_++;
      size *= 2;
    }

    // Allocate free lists for each level
    free_lists_ = new FreeBlock*[num_levels_];
    for (int i = 0; i < num_levels_; i++) {
      free_lists_[i] = nullptr;
    }

    // Initially, add all blocks at the top level
    int top_level = num_levels_ - 1;
    int top_block_size = min_block_size << top_level;

    for (int addr = 0; addr < ram_size; addr += top_block_size) {
      add_free_block(top_level, addr);
    }
  }

  ~BuddyAllocator() {
    // Free all free list nodes
    for (int i = 0; i < num_levels_; i++) {
      FreeBlock* curr = free_lists_[i];
      while (curr) {
        FreeBlock* next = curr->next;
        delete curr;
        curr = next;
      }
    }
    delete[] free_lists_;
  }

  /**
   * @brief Allocate a block with the given size at the minimum available
   * address.
   *
   * @param size The size of the block.
   * @return int The address of the block. Return -1 if the block cannot be
   * allocated.
   */
  int malloc(int size) {
    int level = get_level(size);
    if (level < 0) return -1;

    // Find the minimum aligned address that is available
    for (int addr = 0; addr < ram_size_; addr += size) {
      if (try_allocate_at_internal(addr, size)) {
        return addr;
      }
    }

    return -1;
  }

  /**
   * @brief Allocate a block with the given size at the given address.
   *
   * @param addr The address of the block.
   * @param size The size of the block.
   * @return int The address of the block. Return -1 if the block cannot be
   * allocated.
   */
  int malloc_at(int addr, int size) {
    if (try_allocate_at_internal(addr, size)) {
      return addr;
    }
    return -1;
  }

  /**
   * @brief Deallocate a block with the given size at the given address.
   *
   * @param addr The address of the block. It is ensured that the block is
   * allocated before.
   * @param size The size of the block.
   */
  void free_at(int addr, int size) {
    int level = get_level(size);

    // Add the block back to the free list
    add_free_block(level, addr);

    // Try to merge with buddy
    merge_buddies(level, addr);
  }

private:
  struct FreeBlock {
    int addr;
    FreeBlock* next;

    FreeBlock(int a) : addr(a), next(nullptr) {}
  };

  int ram_size_;
  int min_block_size_;
  int num_levels_;
  FreeBlock** free_lists_;

  int get_level(int size) {
    int level = 0;
    int block_size = min_block_size_;
    while (block_size < size) {
      block_size *= 2;
      level++;
    }
    if (level >= num_levels_) return -1;
    return level;
  }

  int get_block_size(int level) {
    return min_block_size_ << level;
  }

  void add_free_block(int level, int addr) {
    FreeBlock* block = new FreeBlock(addr);

    // Insert in sorted order (for easier minimum address allocation)
    if (!free_lists_[level] || free_lists_[level]->addr > addr) {
      block->next = free_lists_[level];
      free_lists_[level] = block;
    } else {
      FreeBlock* curr = free_lists_[level];
      while (curr->next && curr->next->addr < addr) {
        curr = curr->next;
      }
      block->next = curr->next;
      curr->next = block;
    }
  }

  bool remove_free_block(int level, int addr) {
    FreeBlock** curr = &free_lists_[level];
    while (*curr) {
      if ((*curr)->addr == addr) {
        FreeBlock* to_delete = *curr;
        *curr = (*curr)->next;
        delete to_delete;
        return true;
      }
      curr = &((*curr)->next);
    }
    return false;
  }

  bool has_free_block(int level, int addr) {
    FreeBlock* curr = free_lists_[level];
    while (curr) {
      if (curr->addr == addr) return true;
      curr = curr->next;
    }
    return false;
  }

  bool try_allocate_at_internal(int addr, int size) {
    int level = get_level(size);
    if (level < 0) return false;

    // Check if we can allocate at this level and address
    return allocate_at_level(level, addr);
  }

  bool allocate_at_level(int level, int addr) {
    int block_size = get_block_size(level);

    // Check if there's a free block at this level and address
    if (has_free_block(level, addr)) {
      remove_free_block(level, addr);
      return true;
    }

    // Try to split a block from a higher level
    if (level + 1 < num_levels_) {
      int parent_size = get_block_size(level + 1);
      int parent_addr = (addr / parent_size) * parent_size;

      if (allocate_at_level(level + 1, parent_addr)) {
        // Split the parent block
        int buddy_addr = parent_addr + (parent_addr == addr ? block_size : 0);
        if (parent_addr != addr) {
          buddy_addr = parent_addr;
        } else {
          buddy_addr = parent_addr + block_size;
        }

        // Add the buddy to free list at current level
        add_free_block(level, buddy_addr);

        // The target block is now available (we just split it)
        return true;
      }
    }

    return false;
  }

  int get_buddy_addr(int addr, int level) {
    int block_size = get_block_size(level);
    // XOR with block_size to get buddy address
    return addr ^ block_size;
  }

  void merge_buddies(int level, int addr) {
    if (level >= num_levels_ - 1) {
      return; // Top level, can't merge further
    }

    int buddy_addr = get_buddy_addr(addr, level);

    // Check if buddy is free
    if (has_free_block(level, buddy_addr)) {
      // Remove both blocks
      remove_free_block(level, addr);
      remove_free_block(level, buddy_addr);

      // Add merged block to next level
      int parent_addr = addr < buddy_addr ? addr : buddy_addr;
      add_free_block(level + 1, parent_addr);

      // Recursively try to merge at higher level
      merge_buddies(level + 1, parent_addr);
    }
  }
};

} // namespace sjtu
