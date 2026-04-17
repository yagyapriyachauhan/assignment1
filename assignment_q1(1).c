/*
 * =============================================================
 * Assignment 1 - Question 1
 * DSUC+DBMS, 1st MCA, HBTU Kanpur
 * Subject: Data Structures & Databases
 *
 * Generic Key-Value Record Management System
 * Supports: Sorting, Insert, Delete, Update
 * Operations performed in RAM; written to files on demand.
 * =============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <time.h>
#include <sys/stat.h>

/* ---------------------------------------------------------------
 * CONSTANTS
 * ------------------------------------------------------------- */
#define MAX_FIELDS      50
#define MAX_FIELD_LEN   100
#define MAX_RECORDS     1000
#define MAX_FILENAME    256
#define MAX_FILES       500

/* ---------------------------------------------------------------
 * DATA STRUCTURE DESIGN
 *
 * Each file = one Record.
 * Each record has N key-value pairs (fields).
 * All records are stored in a linked list in RAM.
 * ------------------------------------------------------------- */

/* One key-value pair, e.g. "Name" -> "Balendra Singh" */
typedef struct Field {
    char key[MAX_FIELD_LEN];
    char value[MAX_FIELD_LEN];
} Field;

/* One record = one student file */
typedef struct Record {
    Field   fields[MAX_FIELDS];   /* array of key-value pairs       */
    int     field_count;          /* how many fields this record has */
    char    source_file[MAX_FILENAME]; /* original file path         */
    int     is_deleted;           /* soft-delete flag               */
    struct Record *next;          /* linked-list pointer            */
} Record;

/* Global linked list head */
Record *head = NULL;
int total_records = 0;

/* ---------------------------------------------------------------
 * UTILITY: trim leading/trailing spaces and trailing comma
 * ------------------------------------------------------------- */
void trim(char *s) {
    /* trim leading spaces */
    int start = 0;
    while (s[start] == ' ' || s[start] == '\t') start++;
    int len = (int)strlen(s + start);
    memmove(s, s + start, len + 1);

    /* trim trailing spaces, newlines, commas */
    len = (int)strlen(s);
    while (len > 0 && (s[len-1] == ' ' || s[len-1] == '\n' ||
                        s[len-1] == '\r' || s[len-1] == ','  ||
                        s[len-1] == '\t')) {
        s[--len] = '\0';
    }
}

/* ---------------------------------------------------------------
 * PARSE one file into a Record node
 * Format:  Key:Value,
 * ------------------------------------------------------------- */
Record *parse_file(const char *filepath) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        printf("[ERROR] Cannot open file: %s\n", filepath);
        return NULL;
    }

    Record *rec = (Record *)calloc(1, sizeof(Record));
    if (!rec) { fclose(fp); return NULL; }

    strncpy(rec->source_file, filepath, MAX_FILENAME - 1);
    rec->field_count = 0;
    rec->is_deleted  = 0;
    rec->next        = NULL;

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        /* skip empty lines */
        char trimmed[512];
        strncpy(trimmed, line, 511);
        trim(trimmed);
        if (strlen(trimmed) == 0) continue;

        /* find first ':' to split key and value */
        char *colon = strchr(trimmed, ':');
        if (!colon) continue; /* skip malformed lines */

        *colon = '\0';
        char *key   = trimmed;
        char *value = colon + 1;

        trim(key);
        trim(value);

        if (rec->field_count < MAX_FIELDS) {
            strncpy(rec->fields[rec->field_count].key,   key,   MAX_FIELD_LEN - 1);
            strncpy(rec->fields[rec->field_count].value, value, MAX_FIELD_LEN - 1);
            rec->field_count++;
        }
    }

    fclose(fp);
    return rec;
}

/* ---------------------------------------------------------------
 * APPEND a record to the linked list
 * ------------------------------------------------------------- */
void append_record(Record *rec) {
    if (!head) {
        head = rec;
    } else {
        Record *cur = head;
        while (cur->next) cur = cur->next;
        cur->next = rec;
    }
    total_records++;
}

/* ---------------------------------------------------------------
 * LOAD all .txt files from a directory into RAM
 * ------------------------------------------------------------- */
void load_directory(const char *dirpath) {
    DIR *dir = opendir(dirpath);
    if (!dir) {
        printf("[ERROR] Cannot open directory: %s\n", dirpath);
        return;
    }

    struct dirent *entry;
    int loaded = 0;
    while ((entry = readdir(dir)) != NULL) {
        /* only process .txt files */
        char *dot = strrchr(entry->d_name, '.');
        if (!dot || strcmp(dot, ".txt") != 0) continue;

        char filepath[512];
        snprintf(filepath, sizeof(filepath), "%s/%s", dirpath, entry->d_name);

        Record *rec = parse_file(filepath);
        if (rec) {
            append_record(rec);
            loaded++;
        }
    }
    closedir(dir);
    printf("[INFO] Loaded %d records from '%s'\n", loaded, dirpath);
}

/* ---------------------------------------------------------------
 * DISPLAY one record
 * ------------------------------------------------------------- */
void display_record(Record *rec) {
    if (!rec || rec->is_deleted) return;
    printf("  [File: %s]\n", rec->source_file);
    for (int i = 0; i < rec->field_count; i++) {
        printf("    %-20s: %s\n", rec->fields[i].key, rec->fields[i].value);
    }
    printf("\n");
}

/* ---------------------------------------------------------------
 * DISPLAY ALL records in RAM
 * ------------------------------------------------------------- */
void display_all() {
    Record *cur = head;
    int idx = 1;
    int count = 0;
    while (cur) {
        if (!cur->is_deleted) {
            printf("--- Record %d ---\n", idx++);
            display_record(cur);
            count++;
        }
        cur = cur->next;
    }
    if (count == 0) printf("[INFO] No records found.\n");
}

/* ---------------------------------------------------------------
 * GET value of a field by key from a record
 * Returns NULL if not found
 * ------------------------------------------------------------- */
char *get_field_value(Record *rec, const char *key) {
    for (int i = 0; i < rec->field_count; i++) {
        if (strcasecmp(rec->fields[i].key, key) == 0)
            return rec->fields[i].value;
    }
    return NULL;
}

/* ---------------------------------------------------------------
 * SORTING: Bubble Sort on linked list by a given header
 * (Works for both string and numeric values)
 * ------------------------------------------------------------- */
int is_numeric(const char *s) {
    if (!s || *s == '\0') return 0;
    char *end;
    strtod(s, &end);
    return (*end == '\0');
}

/* Swap field data between two records */
void swap_records(Record *a, Record *b) {
    /* swap all fields */
    Field   tmp_fields[MAX_FIELDS];
    int     tmp_fc;
    char    tmp_file[MAX_FILENAME];
    int     tmp_del;

    memcpy(tmp_fields, a->fields,      sizeof(a->fields));
    tmp_fc  = a->field_count;
    strncpy(tmp_file, a->source_file, MAX_FILENAME - 1);
    tmp_del = a->is_deleted;

    memcpy(a->fields,      b->fields,      sizeof(b->fields));
    a->field_count = b->field_count;
    strncpy(a->source_file, b->source_file, MAX_FILENAME - 1);
    a->is_deleted = b->is_deleted;

    memcpy(b->fields,      tmp_fields,    sizeof(tmp_fields));
    b->field_count = tmp_fc;
    strncpy(b->source_file, tmp_file, MAX_FILENAME - 1);
    b->is_deleted = tmp_del;
}

void sort_by_header(const char *header) {
    if (!head) { printf("[INFO] No records loaded.\n"); return; }

    int swapped;
    Record *ptr;
    Record *last = NULL;

    do {
        swapped = 0;
        ptr = head;
        while (ptr->next != last) {
            Record *a = ptr;
            Record *b = ptr->next;

            /* skip deleted */
            if (a->is_deleted || b->is_deleted) { ptr = ptr->next; continue; }

            char *va = get_field_value(a, header);
            char *vb = get_field_value(b, header);

            if (!va) va = "";
            if (!vb) vb = "";

            int do_swap = 0;
            if (is_numeric(va) && is_numeric(vb)) {
                do_swap = (atof(va) > atof(vb));
            } else {
                do_swap = (strcasecmp(va, vb) > 0);
            }

            if (do_swap) {
                swap_records(a, b);
                swapped = 1;
            }
            ptr = ptr->next;
        }
        last = ptr;
    } while (swapped);

    printf("[INFO] Records sorted by '%s'.\n", header);
}

/* ---------------------------------------------------------------
 * INSERT new record into RAM
 * ------------------------------------------------------------- */
void insert_record() {
    Record *rec = (Record *)calloc(1, sizeof(Record));
    if (!rec) { printf("[ERROR] Memory allocation failed.\n"); return; }

    printf("Enter number of fields: ");
    scanf("%d", &rec->field_count);
    getchar(); /* consume newline */

    for (int i = 0; i < rec->field_count && i < MAX_FIELDS; i++) {
        printf("  Field %d Key   : ", i+1);
        fgets(rec->fields[i].key, MAX_FIELD_LEN, stdin);
        trim(rec->fields[i].key);

        printf("  Field %d Value : ", i+1);
        fgets(rec->fields[i].value, MAX_FIELD_LEN, stdin);
        trim(rec->fields[i].value);
    }

    printf("Enter a filename for this record (e.g. new_student.txt): ");
    fgets(rec->source_file, MAX_FILENAME, stdin);
    trim(rec->source_file);

    rec->is_deleted = 0;
    rec->next = NULL;

    append_record(rec);
    printf("[INFO] Record inserted in RAM.\n");
}

/* ---------------------------------------------------------------
 * SEARCH: find record index by key=value
 * Returns the matching Record* or NULL
 * ------------------------------------------------------------- */
Record *find_record(const char *key, const char *value) {
    Record *cur = head;
    while (cur) {
        if (!cur->is_deleted) {
            char *v = get_field_value(cur, key);
            if (v && strcasecmp(v, value) == 0) return cur;
        }
        cur = cur->next;
    }
    return NULL;
}

/* ---------------------------------------------------------------
 * DELETE record from RAM (soft delete)
 * ------------------------------------------------------------- */
void delete_record() {
    char key[MAX_FIELD_LEN], value[MAX_FIELD_LEN];
    printf("Enter field key to search (e.g. Name): ");
    fgets(key, MAX_FIELD_LEN, stdin); trim(key);
    printf("Enter field value to match: ");
    fgets(value, MAX_FIELD_LEN, stdin); trim(value);

    Record *rec = find_record(key, value);
    if (!rec) {
        printf("[INFO] Record not found.\n");
        return;
    }
    rec->is_deleted = 1;
    printf("[INFO] Record marked as deleted in RAM.\n");
}

/* ---------------------------------------------------------------
 * UPDATE existing record in RAM
 * ------------------------------------------------------------- */
void update_record() {
    char key[MAX_FIELD_LEN], value[MAX_FIELD_LEN];
    printf("Enter field key to search (e.g. Name): ");
    fgets(key, MAX_FIELD_LEN, stdin); trim(key);
    printf("Enter field value to match: ");
    fgets(value, MAX_FIELD_LEN, stdin); trim(value);

    Record *rec = find_record(key, value);
    if (!rec) {
        printf("[INFO] Record not found.\n");
        return;
    }

    printf("Which field do you want to update?\n");
    for (int i = 0; i < rec->field_count; i++) {
        printf("  %d. %s = %s\n", i+1, rec->fields[i].key, rec->fields[i].value);
    }
    printf("Enter field number (1-%d): ", rec->field_count);
    int choice;
    scanf("%d", &choice); getchar();

    if (choice < 1 || choice > rec->field_count) {
        printf("[ERROR] Invalid choice.\n");
        return;
    }

    printf("New value for '%s': ", rec->fields[choice-1].key);
    fgets(rec->fields[choice-1].value, MAX_FIELD_LEN, stdin);
    trim(rec->fields[choice-1].value);

    printf("[INFO] Record updated in RAM.\n");
}

/* ---------------------------------------------------------------
 * WRITE all (non-deleted) records back to their files
 * ------------------------------------------------------------- */
void write_record_to_file(Record *rec) {
    FILE *fp = fopen(rec->source_file, "w");
    if (!fp) {
        printf("[ERROR] Cannot write file: %s\n", rec->source_file);
        return;
    }
    for (int i = 0; i < rec->field_count; i++) {
        fprintf(fp, "%s:%s,\n", rec->fields[i].key, rec->fields[i].value);
    }
    fclose(fp);
}

void save_all_to_files() {
    int saved = 0, deleted_files = 0;
    Record *cur = head;
    while (cur) {
        if (!cur->is_deleted) {
            write_record_to_file(cur);
            saved++;
        } else {
            /* Remove the file from disk if record was deleted */
            if (remove(cur->source_file) == 0) deleted_files++;
        }
        cur = cur->next;
    }
    printf("[INFO] Saved %d records to files. Deleted %d files.\n", saved, deleted_files);
}

/* ---------------------------------------------------------------
 * ANALYSIS: print statistics about loaded data
 * ------------------------------------------------------------- */
void analyze_data() {
    int total = 0;
    int max_fields = 0;
    int min_fields = 999;

    /* Collect all unique headers */
    char headers[MAX_FIELDS][MAX_FIELD_LEN];
    int  header_count = 0;

    Record *cur = head;
    while (cur) {
        if (!cur->is_deleted) {
            total++;
            if (cur->field_count > max_fields) max_fields = cur->field_count;
            if (cur->field_count < min_fields) min_fields = cur->field_count;

            for (int i = 0; i < cur->field_count; i++) {
                int found = 0;
                for (int j = 0; j < header_count; j++) {
                    if (strcasecmp(headers[j], cur->fields[i].key) == 0) {
                        found = 1; break;
                    }
                }
                if (!found && header_count < MAX_FIELDS) {
                    strncpy(headers[header_count++], cur->fields[i].key, MAX_FIELD_LEN-1);
                }
            }
        }
        cur = cur->next;
    }

    printf("\n========== DATA ANALYSIS ==========\n");
    printf("  Total Records     : %d\n", total);
    printf("  Max Fields/Record : %d\n", max_fields);
    printf("  Min Fields/Record : %d\n", (total > 0 ? min_fields : 0));
    printf("  Unique Headers    : %d\n", header_count);
    printf("  Headers Found     :");
    for (int i = 0; i < header_count; i++) printf(" [%s]", headers[i]);
    printf("\n====================================\n\n");
}

/* ---------------------------------------------------------------
 * FREE all records from RAM
 * ------------------------------------------------------------- */
void free_all() {
    Record *cur = head;
    while (cur) {
        Record *tmp = cur;
        cur = cur->next;
        free(tmp);
    }
    head = NULL;
    total_records = 0;
}

/* ---------------------------------------------------------------
 * MAIN MENU
 * ------------------------------------------------------------- */
int main() {
    printf("=============================================\n");
    printf("  Generic Record Management System (Q1)    \n");
    printf("  Assignment 1 | 1st MCA | HBTU Kanpur     \n");
    printf("=============================================\n\n");

    int running = 1;
    while (running) {
        printf("\n========== MAIN MENU ==========\n");
        printf(" 1. Load records from directory\n");
        printf(" 2. Display all records (RAM)\n");
        printf(" 3. Analyze loaded data\n");
        printf(" 4. Sort records by header\n");
        printf(" 5. Insert new record\n");
        printf(" 6. Delete a record\n");
        printf(" 7. Update a record\n");
        printf(" 8. Save all changes to files\n");
        printf(" 9. Clear RAM (free all records)\n");
        printf(" 0. Exit\n");
        printf("================================\n");
        printf("Enter choice: ");

        int choice;
        scanf("%d", &choice);
        getchar(); /* consume newline */

        clock_t t_start, t_end;
        double time_taken;

        switch (choice) {
            case 1: {
                char dirpath[512];
                printf("Enter directory path (e.g. MCASampleData1): ");
                fgets(dirpath, sizeof(dirpath), stdin);
                trim(dirpath);
                t_start = clock();
                load_directory(dirpath);
                t_end = clock();
                time_taken = ((double)(t_end - t_start)) / CLOCKS_PER_SEC * 1000.0;
                printf("[TIME] Load time: %.4f ms\n", time_taken);
                break;
            }
            case 2:
                t_start = clock();
                display_all();
                t_end = clock();
                time_taken = ((double)(t_end - t_start)) / CLOCKS_PER_SEC * 1000.0;
                printf("[TIME] Display time: %.4f ms\n", time_taken);
                break;

            case 3:
                analyze_data();
                break;

            case 4: {
                char header[MAX_FIELD_LEN];
                printf("Enter header to sort by (e.g. Name, Maths, RollNo): ");
                fgets(header, MAX_FIELD_LEN, stdin);
                trim(header);
                t_start = clock();
                sort_by_header(header);
                t_end = clock();
                time_taken = ((double)(t_end - t_start)) / CLOCKS_PER_SEC * 1000.0;
                printf("[TIME] Sort time: %.4f ms\n", time_taken);
                display_all();
                break;
            }
            case 5:
                t_start = clock();
                insert_record();
                t_end = clock();
                time_taken = ((double)(t_end - t_start)) / CLOCKS_PER_SEC * 1000.0;
                printf("[TIME] Insert time (excl. input): %.4f ms\n", time_taken);
                break;

            case 6:
                t_start = clock();
                delete_record();
                t_end = clock();
                time_taken = ((double)(t_end - t_start)) / CLOCKS_PER_SEC * 1000.0;
                printf("[TIME] Delete time (excl. input): %.4f ms\n", time_taken);
                break;

            case 7:
                t_start = clock();
                update_record();
                t_end = clock();
                time_taken = ((double)(t_end - t_start)) / CLOCKS_PER_SEC * 1000.0;
                printf("[TIME] Update time (excl. input): %.4f ms\n", time_taken);
                break;

            case 8:
                t_start = clock();
                save_all_to_files();
                t_end = clock();
                time_taken = ((double)(t_end - t_start)) / CLOCKS_PER_SEC * 1000.0;
                printf("[TIME] Save time: %.4f ms\n", time_taken);
                break;

            case 9:
                free_all();
                printf("[INFO] All records cleared from RAM.\n");
                break;

            case 0:
                running = 0;
                printf("Goodbye!\n");
                break;

            default:
                printf("[ERROR] Invalid choice.\n");
        }
    }

    free_all();
    return 0;
}
