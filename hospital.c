#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <errno.h>
#include <limits.h>

#define ROOT_DIR     "/hospital"
#define ADMIN_DIR    "/hospital/admin"
#define DOCTORS_DIR  "/hospital/doctors"
#define PATIENTS_DIR "/hospital/patients"
#define POLICIES_DIR "/hospital/policies"

typedef enum { ROLE_ADMIN, ROLE_DOCTOR, ROLE_PATIENT, ROLE_UNKNOWN } Role;

static char current_user[128] = "unknown";
static Role role = ROLE_UNKNOWN;

/* ------------------------------------------------------------------ */
/* Basic helpers                                                       */
/* ------------------------------------------------------------------ */

static void trim_newline(char *s) {
    s[strcspn(s, "\r\n")] = '\0';
}

static void read_line(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, (int)size, stdin)) {
        printf("\nInput ended. Exiting.\n");
        exit(0);
    }
    trim_newline(buf);
}

/* Ask a yes/no question. Returns 1 only for y/Y. */
static int confirm(const char *prompt) {
    char ans[16];
    read_line(prompt, ans, sizeof(ans));
    return ans[0] == 'y' || ans[0] == 'Y';
}

/* True if p is dir itself or something below dir (exact directory match). */
static int is_under(const char *p, const char *dir) {
    size_t n = strlen(dir);
    return strncmp(p, dir, n) == 0 && (p[n] == '/' || p[n] == '\0');
}

static void own_patient_dir(char *out, size_t n) {
    snprintf(out, n, PATIENTS_DIR "/%s", current_user);
}

/* ------------------------------------------------------------------ */
/* Role detection                                                      */
/* ------------------------------------------------------------------ */

static int in_group_name(const char *group_name) {
    struct passwd *pw = getpwuid(getuid());
    struct group *gr = getgrnam(group_name);
    if (!pw || !gr) return 0;

    if (pw->pw_gid == gr->gr_gid) return 1;

    int ngroups = getgroups(0, NULL);
    if (ngroups <= 0) return 0;

    gid_t *groups = calloc((size_t)ngroups, sizeof(gid_t));
    if (!groups) return 0;

    int actual = getgroups(ngroups, groups);
    if (actual < 0) {
        free(groups);
        return 0;
    }

    int found = 0;
    for (int i = 0; i < actual; i++) {
        if (groups[i] == gr->gr_gid) found = 1;
    }
    free(groups);
    return found;
}

static void detect_role(void) {
    struct passwd *pw = getpwuid(getuid());
    if (pw) snprintf(current_user, sizeof(current_user), "%s", pw->pw_name);

    if (getuid() == 0) role = ROLE_ADMIN;
    else if (in_group_name("hospitaldoctors")) role = ROLE_DOCTOR;
    else if (in_group_name("hospitalpatients")) role = ROLE_PATIENT;
    else role = ROLE_UNKNOWN;
}

static const char *role_name(void) {
    switch (role) {
        case ROLE_ADMIN:   return "Administrator";
        case ROLE_DOCTOR:  return "Doctor";
        case ROLE_PATIENT: return "Patient";
        default:           return "Unknown";
    }
}

/* ------------------------------------------------------------------ */
/* Path checking                                                       */
/* ------------------------------------------------------------------ */

/* Accept only paths relative to /hospital. Prevent absolute paths and traversal. */
static int safe_relative_path(const char *p) {
    if (!p || !*p || p[0] == '/') return 0;
    if (strstr(p, "..") != NULL) return 0;
    if (strchr(p, '\\') != NULL) return 0;
    return 1;
}

static int build_path(const char *relative, char *out, size_t out_size) {
    if (!safe_relative_path(relative)) return 0;
    int n = snprintf(out, out_size, ROOT_DIR "/%s", relative);
    return n > 0 && (size_t)n < out_size;
}

/* Areas where the role may read AND modify. */
static int path_allowed(const char *full_path) {
    if (role == ROLE_ADMIN) return 1;

    if (role == ROLE_DOCTOR)
        return is_under(full_path, DOCTORS_DIR) || is_under(full_path, PATIENTS_DIR);

    if (role == ROLE_PATIENT) {
        char own[PATH_MAX];
        own_patient_dir(own, sizeof(own));
        return is_under(full_path, own);
    }
    return 0;
}

/* Areas where the role may only read (shared hospital policies). */
static int path_readable(const char *full_path) {
    if (path_allowed(full_path)) return 1;
    return role != ROLE_UNKNOWN && is_under(full_path, POLICIES_DIR);
}

/* Top-level folders must never be deleted from inside the program. */
static int is_protected(const char *full_path) {
    static const char *fixed[] = {
        ROOT_DIR, ADMIN_DIR, DOCTORS_DIR, PATIENTS_DIR, POLICIES_DIR, NULL
    };
    for (int i = 0; fixed[i]; i++)
        if (strcmp(full_path, fixed[i]) == 0) return 1;

    if (strncmp(full_path, PATIENTS_DIR "/", strlen(PATIENTS_DIR) + 1) == 0) {
        const char *rest = full_path + strlen(PATIENTS_DIR) + 1;
        if (*rest && strchr(rest, '/') == NULL) return 1; /* a patient's folder */
    }
    return 0;
}

static int run_command(char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }
    if (pid == 0) {
        execvp(argv[0], argv);
        perror("execvp");
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return -1;
    }
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return -1;
}

/* Reads a relative path, builds the full path and checks the role's rights.
 * read_only_ok = 1 also accepts the shared read-only policies folder. */
static int get_allowed_path(const char *prompt, char *full, size_t n, int read_only_ok) {
    char rel[PATH_MAX];
    read_line(prompt, rel, sizeof(rel));
    if (!build_path(rel, full, n)) {
        printf("Invalid path. Enter a relative path under /hospital; '..' is not allowed.\n");
        return 0;
    }
    int ok = read_only_ok ? path_readable(full) : path_allowed(full);
    if (!ok) {
        printf("Access denied for your role.\n");
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* 1. List                                                             */
/* ------------------------------------------------------------------ */

static void list_files(void) {
    char path[PATH_MAX];
    const char *prompt;
    if (role == ROLE_ADMIN)
        prompt = "Path under /hospital (example: admin): ";
    else if (role == ROLE_DOCTOR)
        prompt = "Path under /hospital (example: doctors or patients/patient1): ";
    else
        prompt = "Path under /hospital (example: patients/<your username>): ";

    if (!get_allowed_path(prompt, path, sizeof(path), 1)) return;
    char *args[] = {"ls", "-la", "--", path, NULL};
    run_command(args);
}

/* ------------------------------------------------------------------ */
/* 2. chmod (admin only)                                               */
/* ------------------------------------------------------------------ */

static void change_permissions(void) {
    if (role != ROLE_ADMIN) {
        printf("Only the Administrator can change permissions.\n");
        return;
    }
    char path[PATH_MAX], mode[16];
    if (!get_allowed_path("Path under /hospital: ", path, sizeof(path), 0)) return;
    read_line("Permission mode (example 750): ", mode, sizeof(mode));
    size_t len = strlen(mode);
    if (len < 3 || len > 4) {
        printf("Invalid mode. Use a numeric mode such as 750 or 640.\n");
        return;
    }
    for (size_t i = 0; i < len; i++) {
        if (mode[i] < '0' || mode[i] > '7') {
            printf("Invalid mode. Only digits 0-7 are accepted.\n");
            return;
        }
    }
    char *args[] = {"chmod", mode, path, NULL};
    if (run_command(args) == 0) printf("Permissions changed.\n");
}

/* ------------------------------------------------------------------ */
/* 3. Create / delete                                                  */
/* ------------------------------------------------------------------ */

static void create_delete(void) {
    char path[PATH_MAX], choice[16];
    read_line("Create or delete? (c/d): ", choice, sizeof(choice));
    if (choice[0] != 'c' && choice[0] != 'C' && choice[0] != 'd' && choice[0] != 'D') {
        printf("Choose c or d.\n");
        return;
    }
    if (!get_allowed_path("Target path under /hospital: ", path, sizeof(path), 0)) return;

    int permitted = 0;
    if (role == ROLE_ADMIN) permitted = 1;
    else if (role == ROLE_DOCTOR && is_under(path, DOCTORS_DIR)) permitted = 1;
    else if (role == ROLE_PATIENT && path_allowed(path)) permitted = 1;

    if (!permitted) {
        printf("Your role cannot create/delete in this location.\n");
        return;
    }

    if (choice[0] == 'c' || choice[0] == 'C') {
        char kind[16];
        read_line("File or directory? (f/d): ", kind, sizeof(kind));
        if (kind[0] == 'd' || kind[0] == 'D') {
            char *args[] = {"mkdir", "-p", path, NULL};
            if (run_command(args) == 0) printf("Directory created.\n");
        } else {
            char *args[] = {"touch", path, NULL};
            if (run_command(args) == 0) printf("File created.\n");
        }
    } else {
        if (is_protected(path)) {
            printf("This top-level folder is protected and cannot be deleted.\n");
            return;
        }
        struct stat st;
        if (lstat(path, &st) != 0) {
            perror("Target");
            return;
        }
        if (!confirm("Are you sure you want to delete it? (y/n): ")) {
            printf("Cancelled.\n");
            return;
        }
        if (S_ISDIR(st.st_mode)) {
            if (confirm("It is a directory. Delete it with all its content? (y/n): ")) {
                char *args[] = {"rm", "-r", "--", path, NULL};
                if (run_command(args) == 0) printf("Directory deleted.\n");
            } else {
                char *args[] = {"rmdir", path, NULL};
                if (run_command(args) == 0) printf("Empty directory deleted.\n");
            }
        } else {
            char *args[] = {"rm", "-f", "--", path, NULL};
            if (run_command(args) == 0) printf("File deleted.\n");
        }
    }
}

/* ------------------------------------------------------------------ */
/* 4. Symbolic links (admin only)                                      */
/* ------------------------------------------------------------------ */

static void create_symlink(void) {
    if (role != ROLE_ADMIN) {
        printf("Only the Administrator can create shared symbolic links.\n");
        return;
    }
    char target[PATH_MAX], linkpath[PATH_MAX];
    if (!get_allowed_path("Existing target path under /hospital (example: policies/hospital_policy.txt): ",
                          target, sizeof(target), 0)) return;
    if (!get_allowed_path("New link path under /hospital (example: doctors/policy_link): ",
                          linkpath, sizeof(linkpath), 0)) return;
    char *args[] = {"ln", "-sfn", target, linkpath, NULL};
    if (run_command(args) == 0) printf("Symbolic link created.\n");
}

/* ------------------------------------------------------------------ */
/* 5 / 6. Copy and move                                                */
/* ------------------------------------------------------------------ */

static void copy_move(int move) {
    char source[PATH_MAX], destination[PATH_MAX];
    /* Copy may read from the shared policies folder; move changes the source,
     * so it needs full rights on it. */
    if (!get_allowed_path("Source path under /hospital: ", source, sizeof(source), !move)) return;
    if (!get_allowed_path("Destination path under /hospital: ", destination, sizeof(destination), 0)) return;

    if (move && is_protected(source)) {
        printf("This top-level folder is protected and cannot be moved.\n");
        return;
    }

    if (move) {
        char *args[] = {"mv", "--", source, destination, NULL};
        if (run_command(args) == 0) printf("Moved successfully.\n");
    } else {
        char *args[] = {"cp", "-r", "--", source, destination, NULL};
        if (run_command(args) == 0) printf("Copied successfully.\n");
    }
}

/* ------------------------------------------------------------------ */
/* 7. Redirection (> and >>)                                           */
/* ------------------------------------------------------------------ */

static void redirection_update(void) {
    char path[PATH_MAX], mode[16], content[2048];
    if (!get_allowed_path("File path under /hospital: ", path, sizeof(path), 0)) return;

    read_line("Overwrite (>) or append (>>)? (w/a): ", mode, sizeof(mode));
    if (mode[0] != 'w' && mode[0] != 'W' && mode[0] != 'a' && mode[0] != 'A') {
        printf("Choose w (overwrite) or a (append). Nothing was changed.\n");
        return;
    }
    int append = (mode[0] == 'a' || mode[0] == 'A');

    if (!append && !confirm("Overwrite will erase the old content. Continue? (y/n): ")) {
        printf("Cancelled.\n");
        return;
    }

    read_line("Enter one line of text: ", content, sizeof(content));

    /* The text and the path are passed as arguments ($1, $2), never inside the
     * shell script itself, so they cannot inject shell commands. */
    char *args_w[] = {"sh", "-c", "printf '%s\\n' \"$1\" > \"$2\"", "sh", content, path, NULL};
    char *args_a[] = {"sh", "-c", "printf '%s\\n' \"$1\" >> \"$2\"", "sh", content, path, NULL};
    int rc = run_command(append ? args_a : args_w);
    if (rc == 0) printf("File updated successfully.\n");
}

/* ------------------------------------------------------------------ */
/* 8. Aliases                                                          */
/* ------------------------------------------------------------------ */

static const char *ALIAS_COMMANDS[] = {
    "ls", "cat", "head", "tail", "find", "grep", "pwd", "whoami",
    "id", "date", "stat", "du", "wc", "echo", NULL
};

static int get_bashrc(char *out, size_t n) {
    struct passwd *pw = getpwuid(getuid());
    if (!pw) return 0;
    snprintf(out, n, "%s/.bashrc", pw->pw_dir);
    return 1;
}

/* Alias command: harmless characters only, and the first word must be a known
 * read/list style command. */
static int alias_cmd_ok(const char *cmd) {
    if (!*cmd) return 0;
    for (const char *c = cmd; *c; c++) {
        if (!(isalnum((unsigned char)*c) || strchr(" _./-*,=:@%", *c))) return 0;
    }
    char copy[256];
    snprintf(copy, sizeof(copy), "%s", cmd);
    char *save = NULL;
    char *first = strtok_r(copy, " ", &save);
    if (!first) return 0;
    for (int i = 0; ALIAS_COMMANDS[i]; i++)
        if (strcmp(first, ALIAS_COMMANDS[i]) == 0) return 1;
    return 0;
}

static int alias_name_ok(const char *name) {
    if (!*name || strlen(name) > 32) return 0;
    for (const char *c = name; *c; c++)
        if (!(isalnum((unsigned char)*c) || *c == '_')) return 0;
    return 1;
}

static void alias_add(void) {
    char alias_name[64], command[256];
    read_line("Alias name (letters/numbers/_ only): ", alias_name, sizeof(alias_name));
    if (!alias_name_ok(alias_name)) {
        printf("Invalid alias name.\n");
        return;
    }
    read_line("Command (example: ls -la /hospital/doctors): ", command, sizeof(command));
    if (!alias_cmd_ok(command)) {
        printf("Rejected. Allowed first words: ls cat head tail find grep pwd whoami id date stat du wc echo,\n"
               "and only letters, digits and  space _ . / - * , = : @ %%  characters.\n");
        return;
    }

    char bashrc[PATH_MAX];
    if (!get_bashrc(bashrc, sizeof(bashrc))) return;
    FILE *fp = fopen(bashrc, "a");
    if (!fp) {
        perror("Cannot update .bashrc");
        return;
    }
    fprintf(fp, "alias %s='%s'\n", alias_name, command);
    fclose(fp);
    printf("Alias saved in %s (it works in new shells; use option 'r' to run it here).\n", bashrc);
}

static void alias_list(void) {
    char bashrc[PATH_MAX], line[512];
    if (!get_bashrc(bashrc, sizeof(bashrc))) return;
    FILE *fp = fopen(bashrc, "r");
    if (!fp) {
        printf("No aliases yet (%s does not exist).\n", bashrc);
        return;
    }
    int count = 0;
    printf("Saved aliases:\n");
    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "alias ", 6) == 0) {
            printf("  %s", line);
            count++;
        }
    }
    fclose(fp);
    if (!count) printf("  (none)\n");
}

static void alias_run(void) {
    char name[64], bashrc[PATH_MAX], line[512], found[256] = "", prefix[128];
    read_line("Alias name to run: ", name, sizeof(name));
    if (!alias_name_ok(name)) {
        printf("Invalid alias name.\n");
        return;
    }
    if (!get_bashrc(bashrc, sizeof(bashrc))) return;
    FILE *fp = fopen(bashrc, "r");
    if (!fp) {
        printf("No aliases found.\n");
        return;
    }
    snprintf(prefix, sizeof(prefix), "alias %s='", name);
    while (fgets(line, sizeof(line), fp)) {
        trim_newline(line);
        if (strncmp(line, prefix, strlen(prefix)) == 0) {
            char *cmd = line + strlen(prefix);
            size_t l = strlen(cmd);
            if (l && cmd[l - 1] == '\'') cmd[l - 1] = '\0';
            snprintf(found, sizeof(found), "%s", cmd);   /* the last definition wins */
        }
    }
    fclose(fp);

    if (!*found) {
        printf("Alias '%s' was not found.\n", name);
        return;
    }
    if (!alias_cmd_ok(found)) {
        printf("The saved command is not allowed to run from this program.\n");
        return;
    }

    printf("Running: %s\n", found);
    char *argv[32];
    int n = 0;
    char *save = NULL;
    for (char *tok = strtok_r(found, " ", &save); tok && n < 31; tok = strtok_r(NULL, " ", &save))
        argv[n++] = tok;
    argv[n] = NULL;
    run_command(argv);
}

static void alias_menu(void) {
    char c[16];
    read_line("Alias: (a)dd, (l)ist, (r)un? ", c, sizeof(c));
    if (c[0] == 'a' || c[0] == 'A') alias_add();
    else if (c[0] == 'l' || c[0] == 'L') alias_list();
    else if (c[0] == 'r' || c[0] == 'R') alias_run();
    else printf("Choose a, l or r.\n");
}

/* ------------------------------------------------------------------ */
/* 9. cat / head / tail                                                */
/* ------------------------------------------------------------------ */

static void view_content(void) {
    char path[PATH_MAX], choice[16];
    if (!get_allowed_path("File path under /hospital: ", path, sizeof(path), 1)) return;
    read_line("View with cat, head, or tail? (c/h/t): ", choice, sizeof(choice));
    if (choice[0] == 'h' || choice[0] == 'H') {
        char *args[] = {"head", "-n", "10", "--", path, NULL};
        run_command(args);
    } else if (choice[0] == 't' || choice[0] == 'T') {
        char *args[] = {"tail", "-n", "10", "--", path, NULL};
        run_command(args);
    } else {
        char *args[] = {"cat", "--", path, NULL};
        run_command(args);
    }
}

/* ------------------------------------------------------------------ */
/* 10. find / grep                                                     */
/* ------------------------------------------------------------------ */

static void find_files(void) {
    char kind[16], pattern[256], own_dir[PATH_MAX];
    read_line("Search by name or content? (n/c): ", kind, sizeof(kind));
    int by_content = (kind[0] == 'c' || kind[0] == 'C');

    if (by_content)
        read_line("Text to search for: ", pattern, sizeof(pattern));
    else
        read_line("File/directory name pattern (example: *.txt): ", pattern, sizeof(pattern));

    if (!*pattern) {
        printf("Nothing to search for.\n");
        return;
    }
    if (!by_content && (strchr(pattern, '/') || strstr(pattern, ".."))) {
        printf("Enter a simple file-name pattern only.\n");
        return;
    }

    char *dirs[4];
    int nd = 0;
    if (role == ROLE_ADMIN) {
        dirs[nd++] = ROOT_DIR;
    } else if (role == ROLE_DOCTOR) {
        dirs[nd++] = DOCTORS_DIR;
        dirs[nd++] = PATIENTS_DIR;
        dirs[nd++] = POLICIES_DIR;
    } else if (role == ROLE_PATIENT) {
        own_patient_dir(own_dir, sizeof(own_dir));
        dirs[nd++] = own_dir;
        dirs[nd++] = POLICIES_DIR;
    } else {
        printf("Unknown role.\n");
        return;
    }

    char *args[16];
    int i = 0;
    if (by_content) {
        args[i++] = "grep";
        args[i++] = "-rnI";
        args[i++] = "-e";
        args[i++] = pattern;
        args[i++] = "--";
        for (int d = 0; d < nd; d++) args[i++] = dirs[d];
    } else {
        args[i++] = "find";
        for (int d = 0; d < nd; d++) args[i++] = dirs[d];
        args[i++] = "-name";
        args[i++] = pattern;
        args[i++] = "-print";
    }
    args[i] = NULL;
    run_command(args);
}

/* ------------------------------------------------------------------ */
/* Menu                                                                */
/* ------------------------------------------------------------------ */

static void show_menu(void) {
    printf("\n========================================\n");
    printf("       HOSPITAL MANAGEMENT SYSTEM\n");
    printf("========================================\n");
    printf("Logged in as: %s (%s)\n\n", current_user, role_name());
    printf(" 1. List Files/Directories\n");
    printf(" 2. Change Permissions (Admin)\n");
    printf(" 3. Create/Delete Files or Directories\n");
    printf(" 4. Create Symbolic Link (Admin)\n");
    printf(" 5. Copy Files/Directories\n");
    printf(" 6. Move Files/Directories\n");
    printf(" 7. Redirection - Create/Update File (> and >>)\n");
    printf(" 8. Aliases (add / list / run)\n");
    printf(" 9. View File Content (cat/head/tail)\n");
    printf("10. Find Files/Directories (find/grep)\n");
    printf(" 0. Exit\n");
    printf("----------------------------------------\n");
}

int main(void) {
    char input[32];

    /* New files: rw for owner and group, read for others. The group lets doctors
     * edit patient files; the directory permissions still keep other patients out. */
    umask(002);

    detect_role();

    if (role == ROLE_UNKNOWN) {
        printf("Your Linux account is not configured for this project.\n");
        printf("Run setup.sh, then use root (Administrator), doctor1, patient1 or patient2.\n");
        return 1;
    }

    while (1) {
        show_menu();
        read_line("Enter your choice (0-10): ", input, sizeof(input));

        char *end = NULL;
        errno = 0;
        long choice = strtol(input, &end, 10);
        if (end == input || *end != '\0' || errno != 0) {
            printf("Invalid input. Enter a number from 0 to 10.\n");
            continue;
        }

        switch (choice) {
            case 1:  list_files(); break;
            case 2:  change_permissions(); break;
            case 3:  create_delete(); break;
            case 4:  create_symlink(); break;
            case 5:  copy_move(0); break;
            case 6:  copy_move(1); break;
            case 7:  redirection_update(); break;
            case 8:  alias_menu(); break;
            case 9:  view_content(); break;
            case 10: find_files(); break;
            case 0:  printf("Exiting Hospital Management System. Goodbye!\n"); return 0;
            default: printf("Invalid choice. Enter a number from 0 to 10.\n"); continue;
        }

        printf("\nPress Enter to return to the menu...");
        fflush(stdout);
        if (!fgets(input, sizeof(input), stdin)) return 0;
    }
}
