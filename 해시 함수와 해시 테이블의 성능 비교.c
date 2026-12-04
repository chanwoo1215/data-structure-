#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define MAX_STUDENTS 40000
#define SAMPLE_COUNT 100
#define NAME_LEN 64
#define REPEAT_SEARCHES 100000

typedef struct {
    int id;
    char name[NAME_LEN];
    char gender[8];
    int korean;
    int english;
    int math;
} Student;

typedef struct {
    int occupied; // 0: empty, 1: occupied
    Student data;
} Slot;

typedef struct {
    int m;             // number of buckets
    int s;             // slots per bucket
    int capacity;      // m * s
    Slot* slots;       // array of size m * s
    int collisions;    // total times encountering a slot already occupied by another key
    int max_probe_len; // max slots inspected during a single insertion
} HashTable;

typedef int (*HashFunc)(int id, int m);

/* ---------------- Hash Functions (0 ~ m-1) ---------------- */
int hash_division(int id, int m) {
    int h = id % m;
    if (h < 0) h += m;
    return h;
}

int hash_midsquare(int id, int m) {
    unsigned long long sq = (unsigned long long)id * (unsigned long long)id;
    char buf[32];
    snprintf(buf, sizeof(buf), "%llu", sq);
    int len = (int)strlen(buf);
    int mid = len / 2;
    int start = mid - 2;
    if (start < 0) start = 0;
    char sub[8] = { 0 };
    int copy_len = (len - start < 4) ? (len - start) : 4;
    if (copy_len <= 0) copy_len = len;
    strncpy(sub, buf + start, (size_t)copy_len);
    sub[copy_len] = '\0';
    unsigned long long val = strtoull(sub, NULL, 10);
    return (int)(val % (unsigned long long)m);
}

int hash_folding(int id, int m) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", id);
    int len = (int)strlen(buf);
    int sum = 0;
    for (int i = 0; i < len; i += 2) {
        char part[4] = { 0 };
        int part_len = (i + 2 <= len) ? 2 : (len - i);
        strncpy(part, buf + i, (size_t)part_len);
        part[part_len] = '\0';
        sum += atoi(part);
    }
    int h = sum % m;
    if (h < 0) h += m;
    return h;
}

/* ---------------- Hash Table Operations ---------------- */
HashTable* ht_create(int m, int s) {
    HashTable* ht = (HashTable*)malloc(sizeof(HashTable));
    if (!ht) return NULL;
    ht->m = m;
    ht->s = s;
    ht->capacity = m * s;
    ht->slots = (Slot*)calloc((size_t)ht->capacity, sizeof(Slot));
    if (!ht->slots) {
        free(ht);
        return NULL;
    }
    ht->collisions = 0;
    ht->max_probe_len = 0;
    return ht;
}

void ht_destroy(HashTable* ht) {
    if (!ht) return;
    free(ht->slots);
    free(ht);
}

int ht_insert(HashTable* ht, HashFunc hfn, Student st) {
    int bucket = hfn(st.id, ht->m);
    int start_idx = bucket * ht->s;
    int inspected = 0;

    for (int step = 0; step < ht->capacity; step++) {
        int idx = (start_idx + step) % ht->capacity;
        inspected++;
        if (!ht->slots[idx].occupied) {
            ht->slots[idx].occupied = 1;
            ht->slots[idx].data = st;
            if (inspected > ht->max_probe_len) {
                ht->max_probe_len = inspected;
            }
            return 1;
        }
        else {
            if (ht->slots[idx].data.id != st.id) {
                ht->collisions++;
            }
        }
    }
    if (inspected > ht->max_probe_len) {
        ht->max_probe_len = inspected;
    }
    return 0;
}

const Student* ht_search(const HashTable* ht, HashFunc hfn, int id) {
    int bucket = hfn(id, ht->m);
    int start_idx = bucket * ht->s;
    for (int step = 0; step < ht->capacity; step++) {
        int idx = (start_idx + step) % ht->capacity;
        if (!ht->slots[idx].occupied) {
            return NULL;
        }
        if (ht->slots[idx].data.id == id) {
            return &ht->slots[idx].data;
        }
    }
    return NULL;
}

void print_student_info(const char* method, const Student* st) {
    if (!st) {
        printf("[%s] Student not found.\n", method);
        return;
    }
    int total = st->korean + st->english + st->math;
    printf("[%s] ID: %d | Name: %s | Korean: %d | English: %d | Math: %d | Total: %d\n",
        method, st->id, st->name, st->korean, st->english, st->math, total);
}

/* ---------------- Binary Search ---------------- */
int cmp_student_by_id(const void* a, const void* b) {
    const Student* sa = (const Student*)a;
    const Student* sb = (const Student*)b;
    if (sa->id < sb->id) return -1;
    if (sa->id > sb->id) return 1;
    return 0;
}

const Student* binary_search_student(const Student* sorted_arr, int n, int target_id) {
    int left = 0;
    int right = n - 1;
    while (left <= right) {
        int mid = left + (right - left) / 2;
        if (sorted_arr[mid].id == target_id) {
            return &sorted_arr[mid];
        }
        else if (sorted_arr[mid].id < target_id) {
            left = mid + 1;
        }
        else {
            right = mid - 1;
        }
    }
    return NULL;
}

/* ---------------- CSV Loading & Sampling ---------------- */
int load_students_csv(const char* filename, Student* arr, int max_count) {
    FILE* fp = fopen(filename, "r");
    if (!fp) {
        return -1;
    }
    char line[512];
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return 0;
    }
    int count = 0;
    while (count < max_count && fgets(line, sizeof(line), fp)) {
        char* tok1 = strtok(line, ",\r\n");
        char* tok2 = strtok(NULL, ",\r\n");
        char* tok3 = strtok(NULL, ",\r\n");
        char* tok4 = strtok(NULL, ",\r\n");
        char* tok5 = strtok(NULL, ",\r\n");
        char* tok6 = strtok(NULL, ",\r\n");
        if (tok1 && tok2 && tok3 && tok4 && tok5 && tok6) {
            Student s;
            memset(&s, 0, sizeof(Student));
            s.id = atoi(tok1);
            strncpy(s.name, tok2, NAME_LEN - 1);
            strncpy(s.gender, tok3, sizeof(s.gender) - 1);
            s.korean = atoi(tok4);
            s.english = atoi(tok5);
            s.math = atoi(tok6);
            arr[count++] = s;
        }
    }
    fclose(fp);
    return count;
}

void sample_100_students(const Student* src, int src_count, Student* dst, unsigned int seed) {
    srand(seed);
    if (src_count <= SAMPLE_COUNT) {
        for (int i = 0; i < src_count; i++) dst[i] = src[i];
        return;
    }
    int* indices = (int*)malloc((size_t)src_count * sizeof(int));
    if (!indices) return;
    for (int i = 0; i < src_count; i++) indices[i] = i;
    for (int i = src_count - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int tmp = indices[i];
        indices[i] = indices[j];
        indices[j] = tmp;
    }
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        dst[i] = src[indices[i]];
    }
    free(indices);
}

void print_bucket_key_distribution(const Student* data, int n, HashFunc hfn, int m, const char* label) {
    int* counts = (int*)calloc((size_t)m, sizeof(int));
    if (!counts) return;
    for (int i = 0; i < n; i++) {
        int b = hfn(data[i].id, m);
        counts[b]++;
    }
    int mn = counts[0], mx = counts[0];
    long sum = 0;
    for (int b = 0; b < m; b++) {
        if (counts[b] < mn) mn = counts[b];
        if (counts[b] > mx) mx = counts[b];
        sum += counts[b];
    }
    double mean = (double)sum / m;
    double var_sum = 0.0;
    for (int b = 0; b < m; b++) {
        double diff = (double)counts[b] - mean;
        var_sum += diff * diff;
    }
    printf(" - [%s] Bucket key count (min/max/avg/var): %d / %d / %.2f / %.2f\n",
        label, mn, mx, mean, var_sum / m);
    printf("   Per-bucket keys: ");
    for (int b = 0; b < m; b++) {
        printf("[%d:%d]%s", b, counts[b], (b + 1 < m) ? " " : "\n");
    }
    free(counts);
}

int main(void) {
    const char* csv_path = "dataset_id_ascending(100 sampled).csv";
    static Student all_students[MAX_STUDENTS];
    int total_loaded = load_students_csv(csv_path, all_students, MAX_STUDENTS);
    if (total_loaded <= 0) {
        total_loaded = load_students_csv("dataset_id_ascending (1).csv", all_students, MAX_STUDENTS);
    }
    if (total_loaded <= 0) {
        fprintf(stderr, "Failed to load CSV file. Place the CSV file in the project directory.\n");
        return 1;
    }

    Student sampled[SAMPLE_COUNT];
    sample_100_students(all_students, total_loaded, sampled, 20261204U);

    /* [Experiment 1] Prime vs Non-Prime */
    int m1 = 101, s1 = 2;
    int m2 = 100, s2 = 2;
    HashTable* ht1 = ht_create(m1, s1);
    HashTable* ht2 = ht_create(m2, s2);
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        ht_insert(ht1, hash_division, sampled[i]);
        ht_insert(ht2, hash_division, sampled[i]);
    }

    printf("[Experiment 1] Prime vs Non-Prime\n\n");
    printf("m     s     Capacity     Collisions\n");
    printf("-----------------------------------\n");
    printf("%-5d %-5d %-12d %d\n", ht1->m, ht1->s, ht1->capacity, ht1->collisions);
    printf("%-5d %-5d %-12d %d\n\n", ht2->m, ht2->s, ht2->capacity, ht2->collisions);

    ht_destroy(ht1);
    ht_destroy(ht2);

    /* [Experiment 2] Hash Functions */
    const char* fn_names[3] = { "Division", "Mid-Square", "Folding" };
    HashFunc hfuncs[3] = { hash_division, hash_midsquare, hash_folding };
    int exp2_m = 101, exp2_s = 2;

    printf("[Experiment 2] Hash Functions\n\n");
    printf("Method       Collisions    Max Probe Length\n");
    printf("--------------------------------------------\n");

    for (int f = 0; f < 3; f++) {
        HashTable* ht = ht_create(exp2_m, exp2_s);
        for (int i = 0; i < SAMPLE_COUNT; i++) {
            ht_insert(ht, hfuncs[f], sampled[i]);
        }
        printf("%-12s %10d %17d\n", fn_names[f], ht->collisions, ht->max_probe_len);
        ht_destroy(ht);
    }

    printf("\n* Bucket key distribution (m = %d, n = %d):\n", exp2_m, SAMPLE_COUNT);
    for (int f = 0; f < 3; f++) {
        print_bucket_key_distribution(sampled, SAMPLE_COUNT, hfuncs[f], exp2_m, fn_names[f]);
    }
    printf("\n");

    /* [Experiment 3] Search Performance (Windows High-Resolution Timer) */
    HashTable* search_ht = ht_create(101, 2);
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        ht_insert(search_ht, hash_division, sampled[i]);
    }

    Student sorted_sampled[SAMPLE_COUNT];
    memcpy(sorted_sampled, sampled, sizeof(sampled));
    qsort(sorted_sampled, SAMPLE_COUNT, sizeof(Student), cmp_student_by_id);

    srand(12345U);
    int target_id = sampled[rand() % SAMPLE_COUNT].id;

    volatile int sink = 0;
    const Student* hs_res = NULL;
    LARGE_INTEGER freq, t_start, t_end;
    QueryPerformanceFrequency(&freq);

    QueryPerformanceCounter(&t_start);
    for (int r = 0; r < REPEAT_SEARCHES; r++) {
        hs_res = ht_search(search_ht, hash_division, target_id);
        if (hs_res) sink += hs_res->korean;
    }
    QueryPerformanceCounter(&t_end);
    double hash_total_ms = (double)(t_end.QuadPart - t_start.QuadPart) * 1000.0 / (double)freq.QuadPart;
    double hash_avg_us = (hash_total_ms * 1000.0) / REPEAT_SEARCHES;

    const Student* bs_res = NULL;
    QueryPerformanceCounter(&t_start);
    for (int r = 0; r < REPEAT_SEARCHES; r++) {
        bs_res = binary_search_student(sorted_sampled, SAMPLE_COUNT, target_id);
        if (bs_res) sink += bs_res->math;
    }
    QueryPerformanceCounter(&t_end);
    double bin_total_ms = (double)(t_end.QuadPart - t_start.QuadPart) * 1000.0 / (double)freq.QuadPart;
    double bin_avg_us = (bin_total_ms * 1000.0) / REPEAT_SEARCHES;

    printf("[Experiment 3] Search Performance\n\n");
    printf("Searches : %d\n\n", REPEAT_SEARCHES);
    printf("Method           Total Time     Average Time\n");
    printf("------------------------------------------------\n");
    printf("%-16s %8.4f ms   %9.4f us\n", "Hash Search", hash_total_ms, hash_avg_us);
    printf("%-16s %8.4f ms   %9.4f us\n\n", "Binary Search", bin_total_ms, bin_avg_us);

    print_student_info("Hash Search", hs_res);
    print_student_info("Binary Search", bs_res);
    printf("(Sink value: %d)\n", sink);

    ht_destroy(search_ht);
    return 0;
}
