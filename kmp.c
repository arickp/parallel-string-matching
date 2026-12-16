/***********************************************************************
 * File:        kmp.c
 * Author:      Eric Popelka
 * Description: Knuth-Morris-Pratt string matching in OpenMP
 * Based on:    [CLRS] Cormen et al. Introduction to Algorithms.
 *                  Cambridge, Mass.: McGraw Hill, 2007. 906-932. Print.
 *
 *              [EG]   Evans, D.J. and Ghanemi, S. "Parallel String
 *                  Matching Algorithms." Kybernetes 17.3 (1988): 32-44.
 *                  Web. 1 May 2010.
 ***********************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <ctype.h>
#include <fcntl.h>
#include <math.h>
#include <limits.h>
#include <omp.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "common.h"
#include "kmp.h"

int main(int argc, char *argv[]) {
    BOOL case_sensitive, options_passed;
    char *file_path, *pattern;
    double start1, start2, end1, end2;
    double time1, time2;
    int input_file, p;
    size_t pattern_len;
    unsigned int *prefix_fn;
    kmp_result result;

    #pragma omp parallel
        #pragma omp master
            p = omp_get_num_threads();

    /* Check arguments */
    options_passed = argc > 1 && argv[1][0] == '-';
    if (argc < 3 || (options_passed && argc < 4)) {
        fprintf(stderr, "usage: %s [-i] <file> <pattern>\n", argv[0]);
        fprintf(stderr, "\t-i\t\tmatch without case sensitivity\n");
        fprintf(stderr, "\t<file>\t\tpath to input file\n");
        fprintf(stderr, "\t<pattern>\ttext to match\n");
        return EXIT_FAILURE;
    }

    /* We are case sensitive unless told otherwise */
    if (options_passed && argv[1][1] == 'i') {
        case_sensitive = FALSE;
    } else {
        case_sensitive = TRUE;
    }
    #ifdef DEBUG
    printf("Comparing with%s case sensitivity\n", case_sensitive ? "" : "out");
    #endif

    /* Get the pattern from the command line arguments.
     * If we're case-insensitive then make it all uppercase.
     */
    pattern_len = strlen(argv[2 + options_passed]);
    if (case_sensitive) {
        pattern = (char *)xmalloc(sizeof(char) * (pattern_len + 1));
        strncpy(pattern, argv[2 + options_passed], pattern_len + 1);
    } else {
        pattern = strtoupper(argv[2 + options_passed]);
    }

    /* Open the input file */
    file_path = argv[1 + options_passed];
    if ((input_file = open(file_path, O_RDONLY)) < 0) {
        perror("Error opening input file");
        return EXIT_FAILURE;
    }

    if (!pattern_len) {
        fputs("Pattern must not be empty\n", stderr);
        free(pattern);
        close(input_file);
        return EXIT_FAILURE;
    }

    /* Compute the prefix function */
    start1 = omp_get_wtime();
    prefix_fn = compute_prefix_function(pattern);
    end1 = omp_get_wtime();

    /* Look for matches */
    start2 = omp_get_wtime();
    result = kmp(file_path, input_file, pattern, prefix_fn, case_sensitive, p);
    end2 = omp_get_wtime();

    /* Show the matches */
    print_matches(file_path, input_file, result);

    /* Display performance metrics */
    time1 = end1 - start1;
    time2 = end2 - start2;
    printf("\nnumber of threads:\t%d\n", p);
    printf("compute prefix fn took:\t%.6fs\n", time1);
    printf("string matching took:\t%.6fs\n", time2);
    printf("total:\t\t\t%.6fs\n", time1 + time2);

    /* Clean up */
    clear_kmp_result(&result);
    free(pattern);
    free(prefix_fn);
    if (close(input_file) < 0) {
        perror("Error closing input file");
    }
    close(input_file);
    return EXIT_SUCCESS;
}

/* Function to compute the prefix function 'pi'
 * Based on CLRS (2nd ed.) p. 926
 */
unsigned int *compute_prefix_function(char *pattern) {
    unsigned int k, *prefix_fn, m, q;

    assert(pattern);
    m = strlen(pattern);
    prefix_fn = (unsigned int *)xmalloc(sizeof(unsigned int) * m);
    prefix_fn[0] = 0;
    k = 0;

    for (q = 1; q < m; q++) {
        while (k > 0 && pattern[k] != pattern[q]) {
            k = prefix_fn[k - 1];
        }
        if (pattern[k] == pattern[q]) {
            k++;
        }
        prefix_fn[q] = k;
    }

    #ifdef DEBUG
    puts("Prefix function array:");
    print_uint_array(prefix_fn, m);
    #endif

    return prefix_fn;
}


/* Each task owns a disjoint range of match START positions. Scanning m-1
 * additional bytes preserves boundary-spanning matches without duplicates.
 * Results are task-local and merged in task order, with no shared writes.
 */
kmp_result kmp(char *file_path, int input_file, char *pattern,
    unsigned int *prefix_fn, BOOL case_sensitive, int p) {
    (void)file_path;
    struct stat st;
    if (fstat(input_file, &st) < 0 || st.st_size < 0 ||
        (unsigned long long)st.st_size >= UINT_MAX) {
        fputs("Input must be a readable file smaller than UINT_MAX bytes\n", stderr);
        exit(EXIT_FAILURE);
    }
    size_t n = (size_t)st.st_size, m = strlen(pattern);
    unsigned char *text = xmalloc(n ? n : 1);
    size_t loaded = 0;
    while (loaded < n) {
        ssize_t got = pread(input_file, text + loaded, n - loaded, (off_t)loaded);
        if (got <= 0) { fputs("Could not read complete input\n", stderr); exit(EXIT_FAILURE); }
        loaded += (size_t)got;
    }
    kmp_result result = {0};
    result.bytes_read = (ssize_t)n;
    result.line_offsets_capacity = n + 1;
    result.line_offsets = xmalloc((n + 1) * sizeof(unsigned int));
    result.line_offsets[0] = 0;
    result.num_lines = 1;
    for (size_t i = 0; i < n; ++i)
        if (text[i] == '\n') result.line_offsets[result.num_lines++] = (unsigned int)(i + 1);
    kmp_result *parts = calloc((size_t)p, sizeof(*parts));
    if (!parts) { fputs("Out of memory\n", stderr); exit(EXIT_FAILURE); }
    #pragma omp parallel for num_threads(p) schedule(static, 1)
    for (int task = 0; task < p; ++task) {
        size_t begin = n * (size_t)task / (size_t)p;
        size_t end = n * (size_t)(task + 1) / (size_t)p;
        size_t scan_end = end + m - 1;
        if (scan_end > n) scan_end = n;
        size_t q = 0;
        kmp_result *local = &parts[task];
        local->matches_capacity = MATCHES_INITIAL_CAPACITY;
        local->matches = xmalloc(local->matches_capacity * sizeof(kmp_match));
        for (size_t i = begin; i < scan_end; ++i) {
            unsigned char c = case_sensitive ? text[i] : (unsigned char)toupper(text[i]);
            while (q && (unsigned char)pattern[q] != c) q = prefix_fn[q - 1];
            if ((unsigned char)pattern[q] == c) ++q;
            if (q == m) {
                size_t start = i + 1 - m;
                if (start >= begin && start < end) {
                    local->matches = ensure_capacity(local->matches, &local->matches_capacity,
                        local->num_matches + 1, sizeof(kmp_match));
                    local->matches[local->num_matches++] = (kmp_match){0, (unsigned int)start, (unsigned int)m};
                }
                q = prefix_fn[q - 1];
            }
        }
    }
    result.matches_capacity = MATCHES_INITIAL_CAPACITY;
    result.matches = xmalloc(result.matches_capacity * sizeof(kmp_match));
    for (int task = 0; task < p; ++task) {
        kmp_result *local = &parts[task];
        for (size_t j = 0; j < local->num_matches; ++j) {
            kmp_match match = local->matches[j];
            unsigned int absolute = match.offset;
            size_t lo = 0, hi = result.num_lines;
            while (lo + 1 < hi) {
                size_t mid = lo + (hi - lo) / 2;
                if (result.line_offsets[mid] <= absolute) lo = mid; else hi = mid;
            }
            match.lineno = (unsigned int)lo;
            match.offset = absolute - result.line_offsets[lo];
            result.matches = ensure_capacity(result.matches, &result.matches_capacity,
                result.num_matches + 1, sizeof(kmp_match));
            result.matches[result.num_matches++] = match;
        }
        free(local->matches);
    }
    free(parts);
    free(text);
    return result;
}
