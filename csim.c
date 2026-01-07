#include "cachelab.h"
#include <getopt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    int valid;
    unsigned long tag;
    int recent;
    int dirty_bit;
} cache_set_t;

typedef cache_set_t *cache_set_ptr;

//------------------------------------------------------------------------------

cache_set_ptr *create_cache(unsigned long sets, unsigned long E) {

    cache_set_ptr *new_cache = calloc(sets, sizeof(cache_set_ptr));
    if (new_cache == NULL)
        return NULL;

    for (unsigned long j = 0; j < sets; j++) {
        new_cache[j] = calloc(E, sizeof(cache_set_t));
        if (new_cache[j] == NULL)
            return NULL;
    }

    return new_cache;
}

//------------------------------------------------------------------------------

void free_cache(cache_set_ptr *cache, unsigned long sets) {
    for (unsigned long i = 0; i < sets; i++) {
        free(cache[i]);
    }
    free(cache);
}

//------------------------------------------------------------------------------

void fill_cache_by_line(cache_set_ptr set, unsigned long tag, unsigned long E,
                        int b, int dirty, csim_stats_t *stats, int verbose) {
    int least_recent_num = set[0].recent;
    unsigned long least_recent_ind = 0;
    int most_recent_num = set[0].recent;

    // Find least and most recent for LRU
    for (unsigned long line = 0; line < E; line++) {
        if (set[line].recent < least_recent_num) {
            least_recent_num = set[line].recent;
            least_recent_ind = line;
        }
        if (set[line].recent > most_recent_num) {
            most_recent_num = set[line].recent;
        }
    }

    // Check for cache hit
    for (unsigned long line = 0; line < E; line++) {
        if (set[line].tag == tag && set[line].valid == 1) {
            stats->hits += 1;
            set[line].recent = most_recent_num + 1;
            if (verbose == 1)
                printf("hit\n");

            // Handle dirty bit for store operation
            if (dirty == 1 && set[line].dirty_bit == 0) {
                set[line].dirty_bit = 1;
                stats->dirty_bytes += (1 << b);
            }
            return;
        }
    }

    stats->misses += 1;

    if (set[least_recent_ind].valid == 1) {
        stats->evictions += 1;
        if (verbose == 1)
            printf("miss eviction\n");

        // Handle dirty eviction
        if (set[least_recent_ind].dirty_bit == 1) {
            stats->dirty_evictions += (1 << b);
            stats->dirty_bytes -= (1 << b);
            set[least_recent_ind].dirty_bit = 0;
        }
    } else if (verbose == 1) {
        printf("miss\n");
    }

    set[least_recent_ind].tag = tag;
    set[least_recent_ind].valid = 1;
    set[least_recent_ind].recent = most_recent_num + 1;

    if (dirty == 1 && set[least_recent_ind].dirty_bit == 0) {
        set[least_recent_ind].dirty_bit = 1;
        stats->dirty_bytes += (1 << b);
    }
}

//------------------------------------------------------------------------------

/** Process a memory-access trace file.
 *
 * @param trace Name of the trace file to process.
 * @return 0 if successful, 1 if there were errors.
 */
int process_trace_file(const char *trace, cache_set_ptr *cache, int s,
                       unsigned long E, int b, csim_stats_t *stats,
                       int verbose) {
    FILE *tfp = fopen(trace, "rt");
    if (!tfp) {
        fprintf(stderr, "Error opening file %s\n", trace);
        return 1;
    }

    int LINELEN = 100;
    char linebuf[LINELEN]; // How big should LINELEN be? int parse_error = 0;

    while (fgets(linebuf, LINELEN, tfp)) {
        char command = '\0';
        unsigned long mem_block = 0;
        int size = 0;
        // What do you // What do you // LINELEN -1
        char *arg = strtok(linebuf, " ");
        if (arg != NULL)
            command = *arg;

        arg = strtok(NULL, ",");
        if (arg != NULL)
            mem_block = strtoul(arg, NULL, 16);

        arg = strtok(NULL, "\n");
        if (arg != NULL)
            size = atoi(arg);

        cache_set_ptr set = cache[(mem_block >> b) & ((1 << s) - 1)];
        unsigned long tag = ((unsigned long)mem_block >> s) >> b;

        if (command == 'L' || command == 'S') {
            int dirty = 0;
            if (verbose == 1)
                printf("%c %lu,%d", command, mem_block, size);
            if (command == 'S')
                dirty = 1;
            fill_cache_by_line(set, tag, E, b, dirty, stats, verbose);
        }
    }
    fclose(tfp);
    return 0;
    // Why do I return return parse_error;
}

//------------------------------------------------------------------------------

int main(int argc, char **argv) {
    int s;
    unsigned long E;
    int b;
    char *trace = NULL;
    int verbose = 0;
    int a;

    while ((a = getopt(argc, argv, "s:E:b:t:v")) != -1) {
        switch (a) {
        case 's':
            s = atoi(optarg);

            break;

        case 'E':
            E = strtoul(optarg, NULL, 10);
            ;
            break;

        case 'b':
            b = atoi(optarg);
            break;

        case 't':
            trace = optarg;
            break;

        case 'v':
            verbose = 1;
            break;
        default:
            break;
        }
    }

    cache_set_ptr *cache = NULL;
    unsigned long sets = (1 << s);

    cache = create_cache(sets, E);

    csim_stats_t *stats = calloc(1, sizeof(csim_stats_t));

    process_trace_file(trace, cache, s, E, b, stats, verbose);
    printSummary(stats);
    free_cache(cache, sets);
    return 0;
}
