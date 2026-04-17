/*
 * Assignment 1 - Question 2
 * DSUC+DBMS, 1st MCA, HBTU Kanpur
 *
 * Builds on Q1. Adds:
 *   - Inner Join, Left Join, Right Join, Full Join
 *   - Mini Query Language (SELECT, WHERE, JOIN)
 *   - Execution time for all operations
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <time.h>
#include <ctype.h>

#define MAX_FIELDS    50
#define MAX_FIELD_LEN 100
#define MAX_FILENAME  256

char *strcasestr(const char *haystack, const char *needle) {
    if (!*needle) return (char *)haystack;

    for (; *haystack; haystack++) {
        const char *h = haystack;
        const char *n = needle;

        while (*h && *n && tolower(*h) == tolower(*n)) {
            h++;
            n++;
        }

        if (!*n) return (char *)haystack;
    }
    return NULL;
}

/* ---- same Record struct from Q1 ---- */
typedef struct Field {
    char key[MAX_FIELD_LEN];
    char value[MAX_FIELD_LEN];
} Field;

typedef struct Record {
    Field  fields[MAX_FIELDS];
    int    field_count;
    char   source_file[MAX_FILENAME];
    int    is_deleted;
    struct Record *next;
} Record;

/* Two separate linked lists — one per dataset */
Record *list_A = NULL;
Record *list_B = NULL;

/* -------------------------------------------------------
 * UTILS
 * ----------------------------------------------------- */
void trim(char *s) {
    int start = 0;
    while (s[start] == ' ' || s[start] == '\t') start++;
    int len = strlen(s + start);
    memmove(s, s + start, len + 1);
    len = strlen(s);
    while (len > 0 && (s[len-1]==' '||s[len-1]=='\n'||
                        s[len-1]=='\r'||s[len-1]==','||
                        s[len-1]=='\t'))
        s[--len] = '\0';
}

char *get_val(Record *r, const char *key) {
    for (int i = 0; i < r->field_count; i++)
        if (strcasecmp(r->fields[i].key, key) == 0)
            return r->fields[i].value;
    return NULL;
}

/* -------------------------------------------------------
 * PARSE + LOAD
 * ----------------------------------------------------- */
Record *parse_file(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) return NULL;

    Record *r = calloc(1, sizeof(Record));
    strncpy(r->source_file, path, MAX_FILENAME-1);

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        char tmp[512];
        strncpy(tmp, line, 511);
        trim(tmp);
        if (!strlen(tmp)) continue;
        char *col = strchr(tmp, ':');
        if (!col) continue;
        *col = '\0';
        char *k = tmp, *v = col+1;
        trim(k); trim(v);
        if (r->field_count < MAX_FIELDS) {
            strncpy(r->fields[r->field_count].key,   k, MAX_FIELD_LEN-1);
            strncpy(r->fields[r->field_count].value, v, MAX_FIELD_LEN-1);
            r->field_count++;
        }
    }
    fclose(fp);
    return r;
}

void load_dir(const char *dirpath, Record **list) {
    DIR *d = opendir(dirpath);
    if (!d) { printf("[ERROR] Cannot open: %s\n", dirpath); return; }

    struct dirent *e;
    int count = 0;
    while ((e = readdir(d)) != NULL) {
        char *dot = strrchr(e->d_name, '.');
        if (!dot || strcmp(dot, ".txt")) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dirpath, e->d_name);
        Record *r = parse_file(path);
        if (!r) continue;
        /* append to list */
        if (!*list) { *list = r; }
        else {
            Record *cur = *list;
            while (cur->next) cur = cur->next;
            cur->next = r;
        }
        count++;
    }
    closedir(d);
    printf("[INFO] Loaded %d records from '%s'\n", count, dirpath);
}

void free_list(Record **list) {
    Record *cur = *list;
    while (cur) { Record *t = cur; cur = cur->next; free(t); }
    *list = NULL;
}

/* -------------------------------------------------------
 * DISPLAY a result list
 * ----------------------------------------------------- */
void display_list(Record *list) {
    int idx = 1;
    Record *cur = list;
    while (cur) {
        if (!cur->is_deleted) {
            printf("--- Record %d [%s] ---\n", idx++, cur->source_file);
            for (int i = 0; i < cur->field_count; i++)
                printf("  %-20s: %s\n", cur->fields[i].key, cur->fields[i].value);
            printf("\n");
        }
        cur = cur->next;
    }
    if (idx == 1) printf("[INFO] No records.\n");
}

/* -------------------------------------------------------
 * MERGE two records into one (for join results)
 * prefix B fields with "B_" to avoid key clash
 * ----------------------------------------------------- */
Record *merge_records(Record *a, Record *b) {
    Record *r = calloc(1, sizeof(Record));
    snprintf(r->source_file, MAX_FILENAME, "joined");

    /* copy A fields */
    for (int i = 0; i < a->field_count && r->field_count < MAX_FIELDS; i++) {
        r->fields[r->field_count] = a->fields[i];
        r->field_count++;
    }
    /* copy B fields with B_ prefix */
    for (int i = 0; i < b->field_count && r->field_count < MAX_FIELDS; i++) {
        snprintf(r->fields[r->field_count].key, MAX_FIELD_LEN, "B_%s", b->fields[i].key);
        strncpy(r->fields[r->field_count].value, b->fields[i].value, MAX_FIELD_LEN-1);
        r->field_count++;
    }
    return r;
}

/* NULL record — all fields "NULL" based on a template record */
Record *null_record(Record *tmpl, const char *prefix) {
    Record *r = calloc(1, sizeof(Record));
    snprintf(r->source_file, MAX_FILENAME, "NULL");
    for (int i = 0; i < tmpl->field_count; i++) {
        if (prefix)
            snprintf(r->fields[i].key, MAX_FIELD_LEN, "%s%s", prefix, tmpl->fields[i].key);
        else
            strncpy(r->fields[i].key, tmpl->fields[i].key, MAX_FIELD_LEN-1);
        strncpy(r->fields[i].value, "NULL", MAX_FIELD_LEN-1);
        r->field_count++;
    }
    return r;
}

void append(Record **list, Record *r) {
    if (!*list) { *list = r; return; }
    Record *cur = *list;
    while (cur->next) cur = cur->next;
    cur->next = r;
}

/* -------------------------------------------------------
 * JOIN OPERATIONS
 * key_a = field name in list_A to join on
 * key_b = field name in list_B to join on
 * ----------------------------------------------------- */

/* INNER JOIN — only matching rows */
Record *inner_join(Record *A, Record *B, const char *key_a, const char *key_b) {
    Record *result = NULL;
    for (Record *a = A; a; a = a->next) {
        if (a->is_deleted) continue;
        char *va = get_val(a, key_a);
        if (!va) continue;
        for (Record *b = B; b; b = b->next) {
            if (b->is_deleted) continue;
            char *vb = get_val(b, key_b);
            if (vb && strcasecmp(va, vb) == 0)
                append(&result, merge_records(a, b));
        }
    }
    return result;
}

/* LEFT JOIN — all A rows, matching B or NULL */
Record *left_join(Record *A, Record *B, const char *key_a, const char *key_b) {
    Record *result = NULL;
    for (Record *a = A; a; a = a->next) {
        if (a->is_deleted) continue;
        char *va = get_val(a, key_a);
        int matched = 0;
        for (Record *b = B; b; b = b->next) {
            if (b->is_deleted) continue;
            char *vb = get_val(b, key_b);
            if (va && vb && strcasecmp(va, vb) == 0) {
                append(&result, merge_records(a, b));
                matched = 1;
            }
        }
        if (!matched) {
            Record *nr = null_record(B ? B : a, "B_");
            /* prepend A fields */
            Record *tmp = calloc(1, sizeof(Record));
            for (int i = 0; i < a->field_count; i++)
                tmp->fields[tmp->field_count++] = a->fields[i];
            for (int i = 0; i < nr->field_count; i++)
                tmp->fields[tmp->field_count++] = nr->fields[i];
            snprintf(tmp->source_file, MAX_FILENAME, "left_null");
            free(nr);
            append(&result, tmp);
        }
    }
    return result;
}

/* RIGHT JOIN — all B rows, matching A or NULL */
Record *right_join(Record *A, Record *B, const char *key_a, const char *key_b) {
    Record *result = NULL;
    for (Record *b = B; b; b = b->next) {
        if (b->is_deleted) continue;
        char *vb = get_val(b, key_b);
        int matched = 0;
        for (Record *a = A; a; a = a->next) {
            if (a->is_deleted) continue;
            char *va = get_val(a, key_a);
            if (va && vb && strcasecmp(va, vb) == 0) {
                append(&result, merge_records(a, b));
                matched = 1;
            }
        }
        if (!matched) {
            Record *tmp = calloc(1, sizeof(Record));
            /* A side NULL */
            if (A) {
                Record *nr = null_record(A, NULL);
                for (int i = 0; i < nr->field_count; i++)
                    tmp->fields[tmp->field_count++] = nr->fields[i];
                free(nr);
            }
            for (int i = 0; i < b->field_count; i++) {
                snprintf(tmp->fields[tmp->field_count].key, MAX_FIELD_LEN, "B_%s", b->fields[i].key);
                strncpy(tmp->fields[tmp->field_count].value, b->fields[i].value, MAX_FIELD_LEN-1);
                tmp->field_count++;
            }
            snprintf(tmp->source_file, MAX_FILENAME, "right_null");
            append(&result, tmp);
        }
    }
    return result;
}

/* FULL JOIN — union of left + right */
Record *full_join(Record *A, Record *B, const char *key_a, const char *key_b) {
    Record *result = left_join(A, B, key_a, key_b);

    /* add B rows that had no match in A */
    for (Record *b = B; b; b = b->next) {
        if (b->is_deleted) continue;
        char *vb = get_val(b, key_b);
        int matched = 0;
        for (Record *a = A; a; a = a->next) {
            if (a->is_deleted) continue;
            char *va = get_val(a, key_a);
            if (va && vb && strcasecmp(va, vb) == 0) { matched = 1; break; }
        }
        if (!matched) {
            Record *tmp = calloc(1, sizeof(Record));
            if (A) {
                Record *nr = null_record(A, NULL);
                for (int i = 0; i < nr->field_count; i++)
                    tmp->fields[tmp->field_count++] = nr->fields[i];
                free(nr);
            }
            for (int i = 0; i < b->field_count; i++) {
                snprintf(tmp->fields[tmp->field_count].key, MAX_FIELD_LEN, "B_%s", b->fields[i].key);
                strncpy(tmp->fields[tmp->field_count].value, b->fields[i].value, MAX_FIELD_LEN-1);
                tmp->field_count++;
            }
            snprintf(tmp->source_file, MAX_FILENAME, "full_null");
            append(&result, tmp);
        }
    }
    return result;
}

/* -------------------------------------------------------
 * SAVE result list to a folder
 * ----------------------------------------------------- */
void save_result(Record *list, const char *folder) {
    /* create folder */
    char cmd[300];
    snprintf(cmd, sizeof(cmd), "mkdir -p %s", folder);
    system(cmd);

    int idx = 1;
    for (Record *r = list; r; r = r->next) {
        char path[512];
        snprintf(path, sizeof(path), "%s/result_%d.txt", folder, idx++);
        FILE *fp = fopen(path, "w");
        if (!fp) continue;
        for (int i = 0; i < r->field_count; i++)
            fprintf(fp, "%s:%s,\n", r->fields[i].key, r->fields[i].value);
        fclose(fp);
    }
    printf("[INFO] Saved %d records to '%s/'\n", idx-1, folder);
}


/* -------------------------------------------------------
 * OUR OWN SIMPLE QUERY LANGUAGE
 *
 * Commands (all case-insensitive):
 *
 *   print all from A
 *   print all from B
 *   print row where Name = Rahul Kumar from A
 *   print row where Maths = 95 from A
 *   print col Name,Maths from A
 *   join A and B on RollNo inner
 *   join A and B on RollNo left
 *   join A and B on RollNo right
 *   join A and B on RollNo full
 *   save result to <foldername>
 *   help
 *
 * WHERE fix: value can contain spaces — we read everything
 * between '=' and 'from' so "Name = Rahul Kumar" works fine.
 * ----------------------------------------------------- */

Record *last_result = NULL;  /* stores last join result for save */

/* print fields of one record */
void print_rec(Record *r, char cols[][MAX_FIELD_LEN], int nc, int all) {
    for (int i = 0; i < r->field_count; i++) {
        if (all) {
            printf("  %-20s: %s\n", r->fields[i].key, r->fields[i].value);
        } else {
            for (int j = 0; j < nc; j++)
                if (strcasecmp(r->fields[i].key, cols[j]) == 0)
                    printf("  %-20s: %s\n", r->fields[i].key, r->fields[i].value);
        }
    }
}

/* case-insensitive substring search */
int has_word(char *q, const char *kw) {
    int ql = strlen(q), kl = strlen(kw);
    for (int i = 0; i <= ql - kl; i++)
        if (strncasecmp(q+i, kw, kl) == 0) return 1;
    return 0;
}

/* returns pointer to text right after keyword+space */
char *after(char *q, const char *kw) {
    int ql = strlen(q), kl = strlen(kw);
    for (int i = 0; i <= ql - kl; i++) {
        if (strncasecmp(q+i, kw, kl) == 0) {
            char *p = q + i + kl;
            while (*p == ' ') p++;
            return p;
        }
    }
    return NULL;
}

/* figure out which list from "...from A" or "...from B" at end */
Record *which_list(char *q) {
    /* find last "from" */
    char *found = NULL, *p = q;
    while ((p = strcasestr(p, "from")) != NULL) { found = p; p++; }
    if (!found) return NULL;
    found += 4;
    while (*found == ' ') found++;
    if (toupper(*found) == 'A') return list_A;
    if (toupper(*found) == 'B') return list_B;
    return NULL;
}

void run_query(char *raw) {
    /* copy and trim */
    char q[512];
    strncpy(q, raw, 511); q[511] = '\0';
    int l = strlen(q);
    while (l > 0 && (q[l-1]=='\n'||q[l-1]=='\r'||q[l-1]==' ')) q[--l]='\0';

    if (l == 0) { printf("[QUERY] Empty query.\n"); return; }

    clock_t ts, te;

    /* ---------- help ---------- */
    if (strcasecmp(q, "help") == 0) {
        printf("\n===== Query Language Commands =====\n");
        printf("  print all from A\n");
        printf("  print all from B\n");
        printf("  print row where Name = Rahul Kumar from A\n");
        printf("  print row where Maths = 95 from B\n");
        printf("  print col Name,Maths from A\n");
        printf("  join A and B on RollNo inner\n");
        printf("  join A and B on RollNo left\n");
        printf("  join A and B on RollNo right\n");
        printf("  join A and B on RollNo full\n");
        printf("  save result to <foldername>\n");
        printf("===================================\n");
        return;
    }

    /* ---------- save result to <folder> ---------- */
    if (strncasecmp(q, "save result to", 14) == 0) {
        char *folder = q + 14;
        while (*folder == ' ') folder++;
        if (!last_result) { printf("[QUERY] No result. Run a join first.\n"); return; }
        save_result(last_result, folder);
        return;
    }

    /* ---------- join A and B on <key> <type> ---------- */
    if (strncasecmp(q, "join", 4) == 0) {
        char *on_part = after(q, "on");
        if (!on_part) { printf("[QUERY] Use: join A and B on RollNo inner\n"); return; }
        if (!list_A || !list_B) { printf("[QUERY] Load both A and B first.\n"); return; }

        char jkey[MAX_FIELD_LEN] = "";
        char jtype[20] = "inner";
        sscanf(on_part, "%s %s", jkey, jtype);

        ts = clock();
        if (last_result) free_list(&last_result);
        if      (strcasecmp(jtype,"left") ==0) last_result = left_join (list_A,list_B,jkey,jkey);
        else if (strcasecmp(jtype,"right")==0) last_result = right_join(list_A,list_B,jkey,jkey);
        else if (strcasecmp(jtype,"full") ==0) last_result = full_join (list_A,list_B,jkey,jkey);
        else                                   last_result = inner_join (list_A,list_B,jkey,jkey);
        te = clock();

        printf("\n[%s JOIN on '%s']\n", jtype, jkey);
        display_list(last_result);
        printf("[TIME] %.4f ms\n", ((double)(te-ts))/CLOCKS_PER_SEC*1000.0);
        printf("[INFO] Type 'save result to <folder>' to save.\n");
        return;
    }

    /* ---------- print commands ---------- */
    if (strncasecmp(q, "print", 5) != 0) {
        printf("[QUERY] Unknown command. Type 'help'.\n");
        return;
    }

    Record *src = which_list(q);
    if (!src) { printf("[QUERY] End your query with 'from A' or 'from B'.\n"); return; }

    /* -- print all from A -- */
    if (has_word(q, "print all")) {
        ts = clock();
        int idx = 1;
        for (Record *r = src; r; r = r->next) {
            if (r->is_deleted) continue;
            printf("-- Row %d --\n", idx++);
            print_rec(r, NULL, 0, 1);
            printf("\n");
        }
        te = clock();
        if (idx==1) printf("[QUERY] No records found.\n");
        printf("[TIME] %.4f ms\n", ((double)(te-ts))/CLOCKS_PER_SEC*1000.0);
        return;
    }

    /* -- print col Name,Maths from A -- */
    if (has_word(q, "print col")) {
        char *col_start = after(q, "col");
        if (!col_start) { printf("[QUERY] Missing column names.\n"); return; }

        /* col names end at " from" */
        char col_part[256] = "";
        char *fp = strcasestr(col_start, " from");
        if (fp) strncpy(col_part, col_start, fp - col_start);
        else    strncpy(col_part, col_start, 255);

        char cols[MAX_FIELDS][MAX_FIELD_LEN];
        int nc = 0;
        char tmp[256]; strncpy(tmp, col_part, 255);
        char *t = strtok(tmp, ",");
        while (t && nc < MAX_FIELDS) {
            while (*t==' ') t++;
            strncpy(cols[nc++], t, MAX_FIELD_LEN-1);
            t = strtok(NULL, ",");
        }

        ts = clock();
        int idx = 1;
        for (Record *r = src; r; r = r->next) {
            if (r->is_deleted) continue;
            printf("-- Row %d --\n", idx++);
            print_rec(r, cols, nc, 0);
            printf("\n");
        }
        te = clock();
        if (idx==1) printf("[QUERY] No records.\n");
        printf("[TIME] %.4f ms\n", ((double)(te-ts))/CLOCKS_PER_SEC*1000.0);
        return;
    }

    /* -- print row where Name = Rahul Kumar from A --
     * KEY FIX: value is everything between '=' and last 'from'
     * so multi-word values like "Rahul Kumar" work correctly.
     */
    if (has_word(q, "print row where")) {
        char *where_start = after(q, "where");
        if (!where_start) { printf("[QUERY] Missing condition.\n"); return; }

        char *eq = strchr(where_start, '=');
        if (!eq) { printf("[QUERY] Use: print row where Key = Value from A\n"); return; }

        /* key = text before '=' */
        char wkey[MAX_FIELD_LEN] = "";
        strncpy(wkey, where_start, eq - where_start);
        int kl = strlen(wkey);
        while (kl>0 && wkey[kl-1]==' ') wkey[--kl]='\0';

        /* value = text after '=' until last ' from' */
        char *val_start = eq + 1;
        while (*val_start==' ') val_start++;

        char wval[MAX_FIELD_LEN] = "";
        /* find the LAST occurrence of " from" to handle names like "from" */
        char *last_from = NULL, *scan = val_start;
        while ((scan = strcasestr(scan, " from")) != NULL) { last_from = scan; scan++; }
        if (last_from) strncpy(wval, val_start, last_from - val_start);
        else           strncpy(wval, val_start, MAX_FIELD_LEN-1);
        int vl = strlen(wval);
        while (vl>0 && wval[vl-1]==' ') wval[--vl]='\0';

        ts = clock();
        int idx = 1, found = 0;
        for (Record *r = src; r; r = r->next) {
            if (r->is_deleted) continue;
            char *v = get_val(r, wkey);
            if (v && strcasecmp(v, wval) == 0) {
                printf("-- Row %d --\n", idx++);
                print_rec(r, NULL, 0, 1);
                printf("\n");
                found = 1;
            }
        }
        te = clock();
        if (!found) printf("[QUERY] No record found where %s = %s\n", wkey, wval);
        printf("[TIME] %.4f ms\n", ((double)(te-ts))/CLOCKS_PER_SEC*1000.0);
        return;
    }

    printf("[QUERY] Unknown command. Type 'help'.\n");
}

int main() {
    printf("=============================================\n");
    printf("  Join + Query System (Q2) | 1st MCA HBTU  \n");
    printf("=============================================\n");

    int running = 1;
    while (running) {
        printf("\n===== MENU =====\n");
        printf(" 1. Load Dataset A\n");
        printf(" 2. Load Dataset B\n");
        printf(" 3. Show A / Show B\n");
        printf(" 4. Inner Join\n");
        printf(" 5. Left Join\n");
        printf(" 6. Right Join\n");
        printf(" 7. Full Join\n");
        printf(" 8. Run Query\n");
        printf(" 9. Save Join Result to files\n");
        printf(" 0. Exit\n");
        printf("================\n");
        printf("Choice: ");

        int ch;
        scanf("%d", &ch); getchar();

        char key_a[MAX_FIELD_LEN], key_b[MAX_FIELD_LEN];
        Record *res = NULL;
        clock_t ts, te;

        switch (ch) {
            case 1: {
                char dir[256];
                printf("Directory for A: "); fgets(dir, 256, stdin); trim(dir);
                free_list(&list_A);
                load_dir(dir, &list_A);
                break;
            }
            case 2: {
                char dir[256];
                printf("Directory for B: "); fgets(dir, 256, stdin); trim(dir);
                free_list(&list_B);
                load_dir(dir, &list_B);
                break;
            }
            case 3: {
                printf("Show [A/B]: "); char ab[4]; fgets(ab,4,stdin); trim(ab);
                if (toupper(ab[0])=='A') display_list(list_A);
                else display_list(list_B);
                break;
            }
            case 4:
            case 5:
            case 6:
            case 7: {
                printf("Join key in A: "); fgets(key_a, MAX_FIELD_LEN, stdin); trim(key_a);
                printf("Join key in B: "); fgets(key_b, MAX_FIELD_LEN, stdin); trim(key_b);
                ts = clock();
                if      (ch==4) res = inner_join(list_A, list_B, key_a, key_b);
                else if (ch==5) res = left_join (list_A, list_B, key_a, key_b);
                else if (ch==6) res = right_join(list_A, list_B, key_a, key_b);
                else            res = full_join (list_A, list_B, key_a, key_b);
                te = clock();
                display_list(res);
                printf("[TIME] %.4f ms\n", ((double)(te-ts))/CLOCKS_PER_SEC*1000.0);

                /* ask to save */
                printf("Save result to files? [y/n]: ");
                char yn[4]; fgets(yn, 4, stdin); trim(yn);
                if (tolower(yn[0]) == 'y') {
                    char folder[256];
                    printf("Output folder name: "); fgets(folder, 256, stdin); trim(folder);
                    save_result(res, folder);
                }
                free_list(&res);
                break;
            }
            case 8: {
                printf("\nQuery syntax examples:\n");
                printf("  print all from A\n");
        printf("  print all from B\n");
        printf("  print row where Name = Rahul Kumar from A\n");
        printf("  print row where Maths = 95 from B\n");
        printf("  print col Name,Maths from A\n");
        printf("  join A and B on RollNo inner\n");
        printf("  join A and B on RollNo left\n");
        printf("  join A and B on RollNo right\n");
        printf("  join A and B on RollNo full\n");
                printf("Enter query: ");
                char q[512]; fgets(q, 512, stdin); trim(q);
                run_query(q);
                break;
            }
            case 9: {
                if (!res) { printf("[INFO] No result to save. Run a join first.\n"); break; }
                char folder[256];
                printf("Output folder: "); fgets(folder, 256, stdin); trim(folder);
                save_result(res, folder);
                break;
            }
            case 0: running = 0; break;
            default: printf("Invalid choice.\n");
        }
    }

    free_list(&list_A);
    free_list(&list_B);
    return 0;
}
