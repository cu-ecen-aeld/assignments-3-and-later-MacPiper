/**
 * @file aesd-circular-buffer.c
 * @brief Functions and data related to a circular buffer imlementation
 *
 * @author Dan Walkes, modified by MacPiper
 * @date 2020-03-01
 * @copyright Copyright (c) 2020
 *
 */

#ifdef __KERNEL__
#include <linux/string.h>
#else
#include <string.h>
#endif

#include "aesd-circular-buffer.h"

/**
 * Find the entry containing a byte in the stream ordered from oldest to newest.
 * The caller handles locking.
 *
 * @param buffer Circular buffer to search.
 * @param char_offset Zero-based byte offset from the start of the stream.
 * @param[out] entry_offset_byte_rtn Zero-based offset within the matching entry.
 *                                  Set only when a match is found.
 * @return Pointer to the matching entry, or NULL if the offset is outside
 *         the stream.
 */
struct aesd_buffer_entry *aesd_circular_buffer_find_entry_offset_for_fpos(struct aesd_circular_buffer *buffer,
            size_t char_offset, size_t *entry_offset_byte_rtn )
{
    uint8_t index = buffer->out_offs;
    size_t current_offset = 0;
    int i;
    struct aesd_buffer_entry *entry;

    if (buffer == NULL || entry_offset_byte_rtn == NULL) {
        return NULL;
    }

    for (i = 0; i < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED; i++) {
        if (!buffer->full && index == buffer->in_offs) {
            break;
        }

        entry = &buffer->entry[index];

        if (char_offset < current_offset + entry->size) {
            *entry_offset_byte_rtn = char_offset - current_offset;
            return entry;
        }

        current_offset += entry->size;
        index = (index + 1) % AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED;
    }

    return NULL;
}

/**
 * Append a copy of the entry descriptor, replacing the oldest entry if full.
 * Keep the referenced data valid while it is stored in the buffer. The caller
 * handles locking.
 *
 * @param buffer Circular buffer to update.
 * @param add_entry Entry descriptor to copy.
 * @return Data pointer from the overwritten entry, or NULL if no entry was
 *         overwritten.
 */
const char *aesd_circular_buffer_add_entry(struct aesd_circular_buffer *buffer, const struct aesd_buffer_entry *add_entry)
{
    const char *retval = NULL;
    if (buffer == NULL || add_entry == NULL) {
        return NULL;
    }

    if (buffer->full) {
        buffer->out_offs = (buffer->out_offs + 1) % AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED;
        retval = buffer->entry[buffer->in_offs].buffptr;
    }

    buffer->entry[buffer->in_offs] = *add_entry;
    buffer->in_offs = (buffer->in_offs + 1) % AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED;
    buffer->full = (buffer->in_offs == buffer->out_offs);
    return retval;
}

/**
 * Get the total number of bytes stored in the circular buffer.
 * The caller handles locking.
 *
 * @param buffer Circular buffer to measure.
 * @return Sum of the stored entry sizes in bytes.
 */
size_t aesd_circular_buffer_get_size(const struct aesd_circular_buffer *buffer)
{
    const struct aesd_buffer_entry *entry;
    size_t size = 0;
    uint8_t index;

    AESD_CIRCULAR_BUFFER_FOREACH(entry, buffer, index)
        size += entry->size;

    return size;
}

/**
 * Initialize the circular buffer to an empty state.
 * If reinitializing a buffer, release any owned entry data before this call.
 *
 * @param buffer Circular buffer to initialize.
 */
void aesd_circular_buffer_init(struct aesd_circular_buffer *buffer)
{
    memset(buffer,0,sizeof(struct aesd_circular_buffer));
}

/**
 * Convert an entry index and a byte offset within that entry to a stream offset.
 * The caller handles locking.
 *
 * @param buffer Circular buffer to search.
 * @param entry_offset Zero-based index relative to the oldest completed entry.
 * @param byte_offset Zero-based offset within the entry, less than its size.
 * @return Zero-based byte position in the stream, or -1 if the entry or byte
 *         offset is out of range.
 */
int64_t aesd_circular_buffer_get_fpos(const struct aesd_circular_buffer *buffer,
        unsigned int entry_offset, unsigned int byte_offset)
{
    size_t position = 0;
    uint8_t index = buffer->out_offs;
    unsigned int i;

    for (i = 0; i < AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED; i++) {
        const struct aesd_buffer_entry *entry = &buffer->entry[index];

        if (!buffer->full && index == buffer->in_offs)
            break;

        if (i == entry_offset) {
            if (byte_offset >= entry->size)
                return -1;

            return position + byte_offset;
        }

        position += entry->size;
        index = (index + 1) % AESDCHAR_MAX_WRITE_OPERATIONS_SUPPORTED;
    }

    return -1;
}
