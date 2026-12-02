#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
static double now_us(void) {
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return ((double)counter.QuadPart * 1e6) / (double)freq.QuadPart;
}
#else
static double now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}
#endif

typedef struct {
    int id;
    char name[64];
    char gender[8];
    int korean;
    int english;
    int math;
    int total;
} Student;

typedef struct {
    int max_total;
    int start_idx;
    int end_idx; /* exclusive */
} IndexEntry;

static int cmp_student_total_asc(const void* a, const void* b) {
    const Student* sa = (const Student*)a;
    const Student* sb = (const Student*)b;
    if (sa->total != sb->total) {
        return (sa->total < sb->total) ? -1 : 1;
    }
    if (sa->id != sb->id) {
        return (sa->id < sb->id) ? -1 : 1;
    }
    return 0;
}

static Student* load_students(const char* filename, int* out_count) {
    FILE* fp = fopen(filename, "r");
    if (!fp) {
        perror("Failed to open CSV file");
        return NULL;
    }

    char line[512];
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return NULL;
    } /* skip header */

    int cap = 4096;
    int count = 0;
    Student* arr = (Student*)malloc(sizeof(Student) * (size_t)cap);
    if (!arr) {
        fclose(fp);
        return NULL;
    }

    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;

        Student s;
        memset(&s, 0, sizeof(s));
        /* Format: ID,NAME,GENDER,KOREAN_GRADE,ENGLISH_GRADE,MATH_GRADE */
        char* p1 = strchr(line, ',');
        if (!p1) continue;
        *p1 = '\0';
        s.id = atoi(line);

        char* p2 = strchr(p1 + 1, ',');
        if (!p2) continue;
        *p2 = '\0';
        strncpy(s.name, p1 + 1, sizeof(s.name) - 1);

        char* p3 = strchr(p2 + 1, ',');
        if (!p3) continue;
        *p3 = '\0';
        strncpy(s.gender, p2 + 1, sizeof(s.gender) - 1);

        if (sscanf(p3 + 1, "%d,%d,%d", &s.korean, &s.english, &s.math) != 3) {
            continue;
        }
        s.total = s.korean + s.english + s.math;

        if (count >= cap) {
            cap *= 2;
            Student* tmp = (Student*)realloc(arr, sizeof(Student) * (size_t)cap);
            if (!tmp) {
                free(arr);
                fclose(fp);
                return NULL;
            }
            arr = tmp;
        }
        arr[count++] = s;
    }

    fclose(fp);
    *out_count = count;
    return arr;
}

/* Collect all matching indices around found_idx using identical comparison rules */
static int collect_duplicates(const Student* arr, int n, int found_idx, int target, long long* comps) {
    int matched = 1;
    int left = found_idx - 1;
    while (left >= 0) {
        (*comps)++;
        if (arr[left].total == target) {
            matched++;
            left--;
        }
        else {
            break;
        }
    }

    int right = found_idx + 1;
    while (right < n) {
        (*comps)++;
        if (arr[right].total == target) {
            matched++;
            right++;
        }
        else {
            break;
        }
    }
    return matched;
}

static int binary_search_all(const Student* arr, int n, int target, long long* comps) {
    *comps = 0;
    int low = 0, high = n - 1;
    int found = -1;

    while (low <= high) {
        int mid = low + (high - low) / 2;
        (*comps)++;
        if (arr[mid].total == target) {
            found = mid;
            break;
        }
        (*comps)++;
        if (arr[mid].total < target) {
            low = mid + 1;
        }
        else {
            high = mid - 1;
        }
    }

    if (found == -1) return 0;
    return collect_duplicates(arr, n, found, target, comps);
}

static int interpolation_search_all(const Student* arr, int n, int target, long long* comps) {
    *comps = 0;
    int low = 0, high = n - 1;
    int found = -1;

    while (low <= high) {
        (*comps)++;
        if (arr[high].total == arr[low].total) {
            (*comps)++;
            if (arr[low].total == target) {
                found = low;
            }
            break;
        }

        (*comps)++;
        if (target < arr[low].total) break;

        (*comps)++;
        if (target > arr[high].total) break;

        long long num = (long long)(target - arr[low].total) * (long long)(high - low);
        long long den = (long long)(arr[high].total - arr[low].total);
        int pos = low + (int)(num / den);
        if (pos < low) pos = low;
        if (pos > high) pos = high;

        (*comps)++;
        if (arr[pos].total == target) {
            found = pos;
            break;
        }
        (*comps)++;
        if (arr[pos].total < target) {
            low = pos + 1;
        }
        else {
            high = pos - 1;
        }
    }

    if (found == -1) return 0;
    return collect_duplicates(arr, n, found, target, comps);
}

static IndexEntry* build_index_table(const Student* arr, int n, int m, int* out_m, double* build_us) {
    double t0 = now_us();
    int eff_m = (m > n) ? n : m;
    if (eff_m < 1) eff_m = 1;

    IndexEntry* table = (IndexEntry*)malloc(sizeof(IndexEntry) * (size_t)eff_m);
    if (!table) return NULL;

    int base = n / eff_m;
    int rem = n % eff_m;
    int cur = 0;

    for (int i = 0; i < eff_m; i++) {
        int size = base + (i < rem ? 1 : 0);
        int start = cur;
        int end = cur + size;
        table[i].start_idx = start;
        table[i].end_idx = end;
        table[i].max_total = arr[end - 1].total;
        cur = end;
    }

    double t1 = now_us();
    *out_m = eff_m;
    *build_us = t1 - t0;
    return table;
}

static int indexed_search_all(const Student* arr, const IndexEntry* table, int eff_m, int target, long long* comps) {
    *comps = 0;
    int target_blk = -1;

    for (int i = 0; i < eff_m; i++) {
        (*comps)++;
        if (table[i].max_total >= target) {
            target_blk = i;
            break;
        }
    }

    if (target_blk == -1) return 0;

    int matched = 0;
    int blk = target_blk;
    while (blk < eff_m) {
        int found_in_blk = 0;
        for (int j = table[blk].start_idx; j < table[blk].end_idx; j++) {
            (*comps)++;
            if (arr[j].total == target) {
                matched++;
                found_in_blk = 1;
            }
            else {
                (*comps)++;
                if (arr[j].total > target) {
                    return matched;
                }
            }
        }
        if (!found_in_blk) break;
        blk++;
    }
    return matched;
}

int main(void) {
    const char* csv_path = "dataset_id_ascending (1).csv";
    int n = 0;
    Student* students = load_students(csv_path, &n);
    if (!students || n == 0) {
        printf("No data loaded.\n");
        return 1;
    }

    qsort(students, (size_t)n, sizeof(Student), cmp_student_total_asc);

    /* Includes hit keys across low/mid/high totals and miss keys (out-of-range / absent) */
    const int keys[] = { 12, 75, 114, 149, 184, 240, 290, 0, 3, 300 };
    const int num_keys = (int)(sizeof(keys) / sizeof(keys[0]));
    const int repeats = 2000;

    /* [Experiment 1] Binary Search vs. Interpolation Search */
    long long bs_total_comps = 0, is_total_comps = 0;
    double bs_total_time = 0.0, is_total_time = 0.0;
    volatile int sink = 0;

    for (int r = 0; r < repeats; r++) {
        for (int k = 0; k < num_keys; k++) {
            long long c = 0;
            double t0 = now_us();
            int cnt = binary_search_all(students, n, keys[k], &c);
            double t1 = now_us();
            bs_total_comps += c;
            bs_total_time += (t1 - t0);
            sink += cnt;

            c = 0;
            t0 = now_us();
            cnt = interpolation_search_all(students, n, keys[k], &c);
            t1 = now_us();
            is_total_comps += c;
            is_total_time += (t1 - t0);
            sink += cnt;
        }
    }

    double total_runs = (double)(repeats * num_keys);
    printf("[Experiment 1]\n");
    printf("Method           Avg.Comparisons    Avg.Time\n");
    printf("------------------------------------------------\n");
    printf("Binary Search        %10.2f    %8.4f us\n",
        (double)bs_total_comps / total_runs, bs_total_time / total_runs);
    printf("Interpolation Search %10.2f    %8.4f us\n\n",
        (double)is_total_comps / total_runs, is_total_time / total_runs);

    /* [Experiment 2] Indexed Search across varying m */
    const int m_values[] = { 5, 10, 20, 50, 100, 200, 400, 800, 1600 };
    const int num_m = (int)(sizeof(m_values) / sizeof(m_values[0]));

    printf("[Experiment 2]\n");
    printf("Index Size (m)    Avg.Comparisons    Avg.Time (Search)    Avg.BuildTime\n");
    printf("-------------------------------------------------------------------------\n");

    int best_m = m_values[0];
    double best_avg_comps = 1e18;

    for (int idx = 0; idx < num_m; idx++) {
        int m_req = m_values[idx];
        long long m_comps = 0;
        double m_search_time = 0.0;
        double m_build_time = 0.0;

        for (int r = 0; r < repeats; r++) {
            int eff_m = 0;
            double b_us = 0.0;
            IndexEntry* table = build_index_table(students, n, m_req, &eff_m, &b_us);
            m_build_time += b_us;

            for (int k = 0; k < num_keys; k++) {
                long long c = 0;
                double t0 = now_us();
                int cnt = indexed_search_all(students, table, eff_m, keys[k], &c);
                double t1 = now_us();
                m_comps += c;
                m_search_time += (t1 - t0);
                sink += cnt;
            }
            free(table);
        }

        double avg_c = (double)m_comps / total_runs;
        double avg_s_us = m_search_time / total_runs;
        double avg_b_us = m_build_time / (double)repeats;

        printf("%-17d    %10.2f        %8.4f us       %8.4f us\n",
            m_req, avg_c, avg_s_us, avg_b_us);

        if (avg_c < best_avg_comps) {
            best_avg_comps = avg_c;
            best_m = m_req;
        }
    }

    printf("\nBest Index Size : %d (sink=%d)\n", best_m, sink);

    free(students);
    return 0;
}
