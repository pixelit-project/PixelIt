#pragma once
#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <new>
#include <cstring>

// ESP32 only: owned, bounded bytes survive the caller's temporary JSON string.
// Retain one allocation until disconnect; never allocate for individual frames.
class SocketOutputQueue
{
public:
    static constexpr size_t capacity = 4096;
    bool append(const uint8_t *data, size_t length)
    {
        if (length > capacity - used) return false;
        if (!storage) storage.reset(new (std::nothrow) uint8_t[capacity]);
        if (!storage) return false;
        const size_t tail = (head + used) % capacity;
        const size_t first = length < capacity - tail ? length : capacity - tail;
        memcpy(storage.get() + tail, data, first);
        memcpy(storage.get(), data + first, length - first);
        used += length;
        return true;
    }
    const uint8_t *data() const { return storage.get() + head; }
    size_t contiguous() const { return used < capacity - head ? used : capacity - head; }
    size_t size() const { return used; }
    void consume(size_t length) { head = (head + length) % capacity; used -= length; }
    void reset() { ++epoch; writes = 0; transportReady = false; previewEnabled = true; compactPreview = false; storage.reset(); head = used = 0; fd = -1; progress = 0; enabled = false; failed = false; initialStep = 0; writeLimited = false; retryPending = false; replaceablePreview = false; }
    bool previewEnabled = true;
    bool compactPreview = false;
    bool transportReady = false;
    uint32_t epoch = 0, writes = 0;
    bool enabled = false;
    bool failed = false;
    uint8_t initialStep = 0;
    int fd = -1;
    unsigned long progress = 0;
    unsigned long lastRetry = 0;
    bool writeLimited = false;
    bool retryPending = false;
    bool replaceablePreview = false;
private:
    std::unique_ptr<uint8_t[]> storage;
    size_t head = 0, used = 0;
};
