#include "cache_project.h"

void cache_init(Cache *cache,
                int capacity,
                int replacement_policy,
                int write_policy,
                int allocation_policy) {
    cache->capacity = capacity;
    cache->replacement_policy = replacement_policy;
    cache->write_policy = write_policy;
    cache->allocation_policy = allocation_policy;
    cache->clock = 0;
    cache->random_state = 0;
    cache->hits = 0;
    cache->misses = 0;
    cache->evictions = 0;
    cache->write_backs = 0;
    cache->lower_level_writes = 0;
    for(int i = 0; i < MAX_CACHE_LINES; i += 1){
        cache->lines[i].valid = 0;
        cache->lines[i].line_number = 0;
        cache->lines[i].dirty = 0;
        cache->lines[i].inserted_at = 0;
        cache->lines[i].last_used_at = 0;
    }
}

int cache_find_line(const Cache *cache, int line_number) {
    for(int i = 0; i < MAX_CACHE_LINES; i += 1){
        if(cache->lines[i].valid == 1 && cache->lines[i].line_number == line_number){
            return i;
        }
    }
    return -1;
}

int choose_fifo(const Cache *cache){
    int earliest_time = cache->clock+1;
    int earliest_index = -1;
    for(int i = 0; i < cache->capacity; i+=1){
        if(cache->lines[i].valid == 1 && cache->lines[i].inserted_at < earliest_time){
            earliest_time = cache->lines[i].inserted_at;
            earliest_index = i;
        }
    }
    return earliest_index;
}

int choose_lru(const Cache *cache) {
    int last_used_time = cache->clock+1;
    int last_used_index = -1;
    for(int i = 0; i < cache->capacity; i+=1){
        if(cache->lines[i].valid == 1 && cache->lines[i].last_used_at < last_used_time){
            last_used_time = cache->lines[i].last_used_at;
            last_used_index = i;
        }
    }
    return last_used_index;
}

int choose_random(Cache *cache) {
    
    return supplied_random_slot(cache);

}

void cache_access(Cache *cache, int byte_address, int is_write) {
    cache->clock += 1;

    int requested_line = byte_address / CACHE_LINE_BYTES;
    int line_index = cache_find_line(cache, requested_line);

    if(line_index >= 0){
        cache->hits += 1;
        cache->lines[line_index].last_used_at = cache->clock;

        if(is_write){
            if(cache->write_policy == WRITE_THROUGH){
                cache->lower_level_writes += 1;
            }else{
                cache->lines[line_index].dirty = 1;
            }
        }
        return;
    }

    cache->misses += 1;

    if(is_write && cache->allocation_policy == NO_WRITE_ALLOCATE){
        cache->lower_level_writes += 1;
        return;
    }

    int slot = -1;
    for(int i = 0; i < cache->capacity; i += 1){
        if(cache->lines[i].valid == 0){
            slot = i;
            break;
        }
    }

    if(slot < 0){
        if(cache->replacement_policy == REPLACEMENT_FIFO){
            slot = choose_fifo(cache);
        }else if(cache->replacement_policy == REPLACEMENT_LRU){
            slot = choose_lru(cache);
        }else if(cache->replacement_policy == REPLACEMENT_RANDOM){
            slot = choose_random(cache);
        }

        cache->evictions += 1;
        if(cache->lines[slot].dirty == 1){
            cache->write_backs += 1;
            cache->lower_level_writes += 1;
        }
    }

    cache->lines[slot].valid = 1;
    cache->lines[slot].line_number = requested_line;
    cache->lines[slot].inserted_at = cache->clock;
    cache->lines[slot].last_used_at = cache->clock;

    if(is_write){
        if(cache->write_policy == WRITE_THROUGH){
            cache->lines[slot].dirty = 0;
            cache->lower_level_writes += 1;
        }else{
            cache->lines[slot].dirty = 1;
        }
    }else{
        cache->lines[slot].dirty = 0;
    }
}

void cache_flush(Cache *cache) {
    
    for(int i = 0; i < MAX_CACHE_LINES; i += 1){
        if(cache->lines[i].valid == 1 && cache->lines[i].dirty == 1){
            cache->write_backs += 1;
            cache->lower_level_writes += 1;
            cache->lines[i].dirty = 0;
        }
    }

}
