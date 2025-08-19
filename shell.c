/**
 * shell
 * CS 341 - Spring 2025
 */
#include "format.h"
#include "shell.h"
#include "vector.h"
#include "sstring.h"
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <ctype.h>
#include <sys/stat.h>
#include <fcntl.h>

#define MAX_CMD_LEN 1024


typedef struct process {
    char *command;
    pid_t pid;
} process;



//Vectors
void *process_copy_constructor(void *element);
void process_destructor(void *element);
void *process_default_constructor(void);
vector *process_vector_create(void);

//Helpers
int run_command(vector *history, vector* active_processes, char *command, bool script_flag, bool store_history, bool background);
void reap_background_processes(vector *active_processes);
char **parse_command(const char *command);
void trim_trailing_whitespace(char *str);
void add_to_history(vector *history, const char *command);
void load_history(const char *history_filename, vector *history);
void update_history_file(const char *history_filename, vector *history);
void clean_up(vector* history, vector* active_processes);
void destroy_args(char **argv);
void int_handler(int signal);
void flush();
process *find_process(vector *active_process, pid_t pid);
void remove_process(vector* active_processes, pid_t pid);
process_info *get_process_info(pid_t pid, const char *command);
long get_boot_time(void);
void destroy_info(process_info *info);





int shell(int argc, char *argv[]) {
    // My soul and pride
    signal(SIGINT, int_handler);

    // Delcaring and initializing nonchalant variables and watnot
    vector *active_processes = process_vector_create();
    vector *history = string_vector_create();
    pid_t shell_pid = getpid();
    char *history_filename = NULL;
    char *script_filename = NULL;
    bool script_flag = false;
    int opt;

    // Init active_processes with shell
    process *temp = malloc(sizeof(process));
    temp->command = "./shell";
    temp->pid = getpid();
    vector_push_back(active_processes, (void *)temp);
    free(temp); temp = NULL;

    // Parse options using getopt
    while ((opt = getopt(argc, argv, "h:f:")) != -1)
    {
        switch (opt)
        {
            case 'h':
                history_filename = strdup(optarg);
                break;
            case 'f':
                script_filename = strdup(optarg);
                script_flag = true;
                break;
            default:
                print_usage();
                clean_up(history, active_processes);
                free(history_filename); free(script_filename);
                exit(EXIT_FAILURE);
        }
    }
    
    // Check for any extra unexpected arguments
    if (optind < argc)
    {
        print_usage();
        clean_up(history, active_processes);
        free(history_filename); free(script_filename);
        exit(EXIT_FAILURE);
    }

    // If a history file was provided, load its contents
    if (history_filename)
    {
        // Ensure accessing correct file
        char *temp = history_filename;
        history_filename = get_full_path(history_filename);
        free(temp); temp = NULL;
        
        load_history(history_filename, history);
    }

    // Init script file pointer with file, else fuk outta there
    FILE *script_fp = NULL;
    if (script_filename)
    {
        script_fp = fopen(script_filename, "r");
        if (script_fp == NULL) {
            print_script_file_error();
            clean_up(history, active_processes);
            free(history_filename); free(script_filename);
            exit(EXIT_FAILURE);
        }
    }

    // Buffer and input stream(-f <script> / stdin)
    char input[MAX_CMD_LEN];
    FILE *input_fp = (script_fp) ? script_fp : stdin;

    // Exit status of run_command
    int status = 0; (void)status;
    // START WHILE LOOP
    while (1)
    {
        reap_background_processes(active_processes);
        // Format with dir
        char *cwd = get_full_path(".");
        print_prompt(cwd, shell_pid);
        free(cwd); cwd = NULL;

        // On empty input, checks for EOF, else tomfoolery occured
        if (fgets(input, MAX_CMD_LEN, input_fp) == NULL)
        {
            if(feof(input_fp))
                break;
            else
                continue;
        }

        // Replace string terminator
        input[strcspn(input, "\n")] = '\0';

        // Trim extra whitespaces
        trim_trailing_whitespace(input);

        // Resolves empty input(tomfoolery)
        if(input[0] == '\0')
            continue;

        // Exit
        if (strcmp(input, "exit") == 0)
            break;

        //----------START EXECUTING COMMAND----------//
        //----------START EXECUTING COMMAND----------//
        //----------START EXECUTING COMMAND----------//

        // LOGICAL OPERATORS
        char *op_ptr = NULL;
        int status = EXIT_SUCCESS;

        // && OPERATOR
        if ((op_ptr = strstr(input, " && ")) != NULL)
        {
            // Add full command
            add_to_history(history, input);

            // Check for no goofy fufu on-phonem tomfoolery use of operators   
            if (op_ptr == input || op_ptr == (input + strlen(input) - 4))
            {
                print_invalid_command(input);
                continue;
            }

            size_t len1 = op_ptr - input;
            char *cmd1 = strndup(input, len1);
            char *cmd2 = strdup(op_ptr + 4);  // skip over " && "
            trim_trailing_whitespace(cmd1);

            // Background process handling
            bool background = false;
            size_t len = strlen(cmd1);
            if (len >= 2 && cmd1[len-2] == ' ' && cmd1[len-1] == '&') {
                background = true;
                cmd1[len-2] = '\0';
            }

            // Run the first command.
            status = run_command(history, active_processes, cmd1, script_flag, false, background);
            free(cmd1);

            // Background process handling
            background = false;
            len = strlen(cmd2);
            if (len >= 2 && cmd2[len-2] == ' ' && cmd2[len-1] == '&') {
                background = true;
                cmd2[len-2] = '\0';
            }

            // Only run the second command if the first succeeded.
            if (status == EXIT_SUCCESS) {
                status = run_command(history, active_processes, cmd2, script_flag, false, background);
            }
            free(cmd2);
        }
        // || OPERATOR
        else if ((op_ptr = strstr(input, " || ")) != NULL)
        {
            // Add full command
            add_to_history(history, input);

            // Check for no goofy fufu on-phonem tomfoolery use of operators   
            if (op_ptr == input || op_ptr == (input + strlen(input) - 4))
            {
                print_invalid_command(input);
                continue;
            }

            size_t len1 = op_ptr - input;
            char *cmd1 = strndup(input, len1);
            char *cmd2 = strdup(op_ptr + 4);  // skip over " || "
            trim_trailing_whitespace(cmd1);

            // Background process handling
            bool background = false;
            size_t len = strlen(cmd1);
            if (len >= 2 && cmd1[len-2] == ' ' && cmd1[len-1] == '&') {
                background = true;
                cmd1[len-2] = '\0';
            }

            // Run the first command.
            status = run_command(history, active_processes, cmd1, script_flag, false, background);
            free(cmd1);

            // Background process handling
            background = false;
            len = strlen(cmd2);
            if (len >= 2 && cmd2[len-2] == ' ' && cmd2[len-1] == '&') {
                background = true;
                cmd2[len-2] = '\0';
            }

            // Only run the second command if the first FAILED.
            if (status != EXIT_SUCCESS) {
                status = run_command(history, active_processes, cmd2, script_flag, false, background);
            }
            free(cmd2);
        }
        // ; OPERATOR
        else if ((op_ptr = strstr(input, "; ")) != NULL)
        {
            // Add full command
            add_to_history(history, input);

            // Check for no goofy fufu on-phonem tomfoolery use of operators   
            if (op_ptr == input || op_ptr == (input + strlen(input) - 2))
            {
                print_invalid_command(input);
                continue;
            }

            size_t len1 = op_ptr - input;
            char *cmd1 = strndup(input, len1);
            char *cmd2 = strdup(op_ptr + 2);  // skip over " ; "
            trim_trailing_whitespace(cmd1);

            // Background process handling
            bool background = false;
            size_t len = strlen(cmd1);
            if (len >= 2 && cmd1[len-2] == ' ' && cmd1[len-1] == '&') {
                background = true;
                cmd1[len-2] = '\0';
            }

            // Run the first command.
            status = run_command(history, active_processes, cmd1, script_flag, false, background);
            free(cmd1);

            // Background process handling
            background = false;
            len = strlen(cmd2);
            if (len >= 2 && cmd2[len-2] == ' ' && cmd2[len-1] == '&') {
                background = true;
                cmd2[len-2] = '\0';
            }

            // Run the second command regardless of the first.
            status = run_command(history, active_processes, cmd2, script_flag, false, background);
            free(cmd2);
        }
        else
        {
            // Background process handling
            bool background = false;
            size_t len = strlen(input);
            if (len >= 2 && input[len-2] == ' ' && input[len-1] == '&') {
                background = true;
                input[len-2] = '\0';
                trim_trailing_whitespace(input);
            }

            // No OPERATOR, run on its own.
            status = run_command(history, active_processes, input, script_flag, true, background);
        }
    }

    //----------END OF WHILE LOOP-----------//

    // If using a script file, close dat ho.
    if (script_fp)
    {
        fclose(script_fp);
    }
    
    // Put curr history in dat bih
    if (history_filename)
    {
        update_history_file(history_filename, history);
    }

    // Free up memory
    clean_up(history, active_processes);
    free(script_filename); free(history_filename);

    return 0;
}

// Helpers
int run_command(vector *history, vector* active_processes, char *command, bool script_flag, bool store_history, bool background) {
    // (void)active_processes;
    // Status of forked child
    int status = 0;
    char temp[MAX_CMD_LEN];

    // -f formatting, simulating typed in input
    if (script_flag)
    {
        print_command(command);
    }

    // Parse into string array
    char **argv = parse_command(command);

    //-----------BUILT-IN and EXTERNAL COMMANDS-----------
    // #<n> --> Calls command at history[idx]
    if (argv[0][0] == '#')
    {
        // Ensure valid syntax
        for(size_t i = 1; i < strlen(argv[0]); i++)
        {
            if (!isdigit(argv[0][i]))
            {
                print_invalid_command(command);
                destroy_args(argv); argv = NULL;
                return EXIT_FAILURE;
            }
        }

        // Parse to get index
        size_t idx = strtol(&argv[0][1], NULL, 10);
        
        // Check if valid index
        if (idx < 0 || idx >= vector_size(history))
        {
            print_invalid_index();
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // Grab new command and print
        command = vector_get(history, idx);
        print_command(command);

        // Destroy and get new argv
        destroy_args(argv); argv = NULL;
        argv = parse_command(command);
    }

    // !<prefix> --> Calls earliest matching command
    if (argv[0][0] == '!' && strcmp(argv[0], "!history") != 0)
    {
        char *prefix = strdup(&argv[0][1]);
        size_t len = strlen(prefix);
        bool command_match = false;

        // Finding matching command
        for(size_t i = vector_size(history); i-- > 0;)
        {
            sstring *ss_command = cstr_to_sstring(vector_get(history, i));
            char *command_prefix = sstring_slice(ss_command, 0, len);

            // Set new command
            if (strcmp(prefix, command_prefix) == 0)
            {
                // Mark found
                command_match = true;

                // Set and Print command
                command = sstring_to_cstr(ss_command);
                print_command(command);

                // Free and Set argv
                destroy_args(argv); argv = NULL;
                argv = parse_command(command);

                // Janitor works
                sstring_destroy(ss_command);
                free(command_prefix);
                break;
            }

            // Janitor works
            sstring_destroy(ss_command);
            free(command_prefix);
        }

        // Janitor works
        free(prefix);
        
        // Check if matching command found
        if (!command_match)
        {
            print_no_history_match();
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

    }

    // cd
    if (strcmp("cd", argv[0]) == 0) 
    {
        // Add to history IF no operator used
        if (store_history)
        {
            if (background)
            {
                strcpy(temp, command);
                strcat(temp, " &");
                add_to_history(history, temp);
            }
            else
                add_to_history(history, command);
        }

        // Check cd syntax
        if (argv[1] == NULL || argv[2] != NULL)
        {
            print_invalid_command(command);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // ERROR, compoot no no wanna cd :'(
        if (chdir(argv[1]) == -1)
        {
            print_no_directory(argv[1]);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }
    } 
    // !history
    else if (strcmp("!history", argv[0]) == 0)
    {   // DONT ADD TO HISTORY
        for(size_t i = 0; i < vector_size(history); i++)
        {
            print_history_line(i, vector_get(history, i));
        }
    }
    // kill
    else if (strcmp("kill", argv[0]) == 0)
    {
        // Add to history IF no operator used
        if (store_history)
        {
            if (background)
            {
                strcpy(temp, command);
                strcat(temp, " &");
                add_to_history(history, temp);
            }
            else
                add_to_history(history, command);
        }

        // Check kill syntax
        if (argv[1] == NULL || argv[2] != NULL)
        {
            print_invalid_command(command);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // Convert to pid
        pid_t pid = atoi(argv[1]);
        if (pid <= 0)
        {
            print_no_process_found(pid);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // Call kill
        if (kill(pid, SIGKILL) == -1)
        {
            // pid doesnt have active process
            if (errno == ESRCH)
                print_no_process_found(pid);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }
        // //DEBUG
        // fprintf(stderr, "JKFBDSKJFBKJDSBFKDS\n");
        // for (size_t i = 0; i < vector_size(active_processes); i++)
        // {
        //     process *proc = vector_get(active_processes, i);
        //     fprintf(stderr, "proc->pid: %d\nproc->command: %s\n\n", proc->pid, proc->command);
        // }

        // SIGKILL went YAYYYYYY
        process *proc = find_process(active_processes, pid);
        // fprintf(stderr, "process_pid: %d, given: %d\n", proc->pid, pid);
        print_killed_process(proc->pid, proc->command);
        remove_process(active_processes, pid); proc = NULL;
    }
    // stop
    else if (strcmp("stop", argv[0]) == 0)
    {
        // Add to history IF no operator used
        if (store_history)
        {
            if (background)
            {
                strcpy(temp, command);
                strcat(temp, " &");
                add_to_history(history, temp);
            }
            else
                add_to_history(history, command);
        }

        // Check kill syntax
        if (argv[1] == NULL || argv[2] != NULL)
        {
            print_invalid_command(command);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // Convert pid to num
        pid_t pid = atoi(argv[1]);
        if (pid <= 0)
        {
            print_no_process_found(pid);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // Call kill
        if (kill(pid, SIGSTOP) == -1)
        {
            // pid doesnt have active process
            if (errno == ESRCH)
                print_no_process_found(pid);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }
        // //DEBUG
        // fprintf(stderr, "JKFBDSKJFBKJDSBFKDS\n");
        // for (size_t i = 0; i < vector_size(active_processes); i++)
        // {
        //     process *proc = vector_get(active_processes, i);
        //     fprintf(stderr, "proc->pid: %d\nproc->command: %s\n\n", proc->pid, proc->command);
        // }

        // SIGSTOP went YAYYYYYY
        process *proc = find_process(active_processes, pid);
        // fprintf(stderr, "process_pid: %d, given: %d\n", proc->pid, pid);
        print_stopped_process(proc->pid, proc->command);
        proc = NULL;
    }
    // cont
    else if (strcmp("cont", argv[0]) == 0)
    {
        // Add to history IF no operator used
        if (store_history)
        {
            if (background)
            {
                strcpy(temp, command);
                strcat(temp, " &");
                add_to_history(history, temp);
            }
            else
                add_to_history(history, command);
        }

        // Check kill syntax
        if (argv[1] == NULL || argv[2] != NULL)
        {
            print_invalid_command(command);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // Convert pid to num
        pid_t pid = atoi(argv[1]);
        if (pid <= 0)
        {
            print_no_process_found(pid);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        // Call kill
        if (kill(pid, SIGCONT) == -1)
        {
            // pid doesnt have active process
            if (errno == ESRCH)
                print_no_process_found(pid);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }
        // //DEBUG
        // fprintf(stderr, "JKFBDSKJFBKJDSBFKDS\n");
        // for (size_t i = 0; i < vector_size(active_processes); i++)
        // {
        //     process *proc = vector_get(active_processes, i);
        //     fprintf(stderr, "proc->pid: %d\nproc->command: %s\n\n", proc->pid, proc->command);
        // }

        // SIGSTOP went YAYYYYYY
        process *proc = find_process(active_processes, pid);
        // fprintf(stderr, "process_pid: %d, given: %d\n", proc->pid, pid);
        print_continued_process(proc->pid, proc->command);
        proc = NULL;
    }
    // ps
    else if (strcmp("ps", argv[0]) == 0)
    {
        if (store_history)
        {
            if (background)
            {
                strcpy(temp, command);
                strcat(temp, " &");
                add_to_history(history, temp);

            }
            else
                add_to_history(history, command);
        }

        // Check if valid command
        if (argv[1] != NULL)
        {
            print_invalid_command(command);
            destroy_args(argv); argv = NULL;
            return EXIT_FAILURE;
        }

        print_process_info_header();
        
        for(size_t i = 0; i < vector_size(active_processes); i++)
        {
            process *proc = (process *)vector_get(active_processes, i);
            process_info *info = get_process_info(proc->pid, proc->command);
            print_process_info(info);
            destroy_info(info);
        }
    }
    // External commands <fork>
    else 
    {
        // Add to history IF no operator used
        if (store_history)
        {
            add_to_history(history, command);
        }

        flush(); // Dont fuck with this fucker        
        pid_t pid = fork();

        // Add pid to active_processes
        process *proc = malloc(sizeof(process));
        proc->command = strdup(command);
        proc->pid = pid;
        vector_push_back(active_processes, proc);
        free(proc); proc = NULL;

        if (pid == 0)           // Child process
        {
            if (background)
            {
                // Seperate process group
                if (setpgid(0, 0) == -1)
                {
                    print_setpgid_failed();
                    exit(EXIT_FAILURE);
                }
            }
            
            // Format printing pid used
            print_command_executed(getpid());
            flush();

            // REDIRECTION OPERATORS
            char *redir;
            // Output overwrite: " > "
            if ((redir = strstr(command, " > ")) != NULL) {
                size_t cmd_len = redir - command;
                char *cmd_part = strndup(command, cmd_len);
                char *file_part = strdup(redir + 3);  // Skip " > "
                trim_trailing_whitespace(file_part);
                // Replace the command with just the command part.
                strcpy(command, cmd_part);
                free(cmd_part);
                // Open file for writing (overwrite)
                int fd = open(file_part, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd == -1) {
                    print_redirection_file_error();
                    free(file_part);
                    exit(EXIT_FAILURE);
                }
                // Redirect stdout to the file.
                if (dup2(fd, STDOUT_FILENO) == -1) {
                    print_redirection_file_error();
                    close(fd);
                    free(file_part);
                    exit(EXIT_FAILURE);
                }
                close(fd);
                free(file_part);
            }
            // Output append: " >> "
            else if ((redir = strstr(command, " >> ")) != NULL) {
                size_t cmd_len = redir - command;
                char *cmd_part = strndup(command, cmd_len);
                char *file_part = strdup(redir + 4);  // Skip " >> "
                trim_trailing_whitespace(file_part);
                strcpy(command, cmd_part);
                free(cmd_part);
                // Open file for writing (append mode)
                int fd = open(file_part, O_WRONLY | O_CREAT | O_APPEND, 0644);
                if (fd == -1) {
                    print_redirection_file_error();
                    free(file_part);
                    exit(EXIT_FAILURE);
                }
                if (dup2(fd, STDOUT_FILENO) == -1) {
                    print_redirection_file_error();
                    close(fd);
                    free(file_part);
                    exit(EXIT_FAILURE);
                }
                close(fd);
                free(file_part);
            }
            // Input redirection: " < "
            if ((redir = strstr(command, " < ")) != NULL) {
                size_t cmd_len = redir - command;
                char *cmd_part = strndup(command, cmd_len);
                char *file_part = strdup(redir + 3);  // Skip " < "
                trim_trailing_whitespace(file_part);
                strcpy(command, cmd_part);
                free(cmd_part);
                // Open file for reading
                int fd = open(file_part, O_RDONLY);
                if (fd == -1) {
                    print_redirection_file_error();
                    free(file_part);
                    exit(EXIT_FAILURE);
                }
                if (dup2(fd, STDIN_FILENO) == -1) {
                    print_redirection_file_error();
                    close(fd);
                    free(file_part);
                    exit(EXIT_FAILURE);
                }
                close(fd);
                free(file_part);
            }

            // Re-parse the command so that argv no longer includes redirection tokens.
            destroy_args(argv);
            argv = parse_command(command);

            // Call exec
            execvp(argv[0], argv);

            // EXEC FAIL condition
            print_exec_failed(command);
            exit(EXIT_FAILURE);

        }
        else if (pid > 0)       // Parent process
        {
            if (!background)
            {
                if (waitpid(pid, &status, 0) == -1) {
                    print_wait_failed();
                    destroy_args(argv); argv = NULL;
                    remove_process(active_processes, pid);
                    return EXIT_FAILURE;
                }
            }
        }
        else                    // Failed fork
        {
            print_fork_failed();
            destroy_args(argv); argv = NULL;
            remove_process(active_processes, pid);
            return EXIT_FAILURE;
        }
        
        // Process finished, remove from active_processes if foreground
        if (!background)
        {
            remove_process(active_processes, pid);

            // Checks how process exited
            if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
            {
                destroy_args(argv); argv = NULL;
                return EXIT_FAILURE;
            }
        }
    }

    // La di da di do type shi
    destroy_args(argv); argv = NULL;
    return EXIT_SUCCESS;
}

void reap_background_processes(vector *active_processes) {
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        // Remove the process from the active_processes vector.
        for (size_t i = 0; i < vector_size(active_processes); i++) {
            process *proc = (process *)vector_get(active_processes, i);
            if (proc->pid == pid) {
                vector_erase(active_processes, i);
                break;
            }
        }
    }
}

char **parse_command(const char *command) {
    sstring *cmd_str = cstr_to_sstring(command);
    
    vector *tokens = sstring_split(cmd_str, ' ');
    
    size_t argc = vector_size(tokens);
    
    char **argv = malloc((argc + 1) * sizeof(char *));
    if (argv == NULL)
        exit(EXIT_FAILURE);
    
    for (size_t i = 0; i < argc; i++) {
        argv[i] = strdup((char *)vector_get(tokens, i));
    }
    
    argv[argc] = NULL;
    
    sstring_destroy(cmd_str);
    vector_destroy(tokens);
    
    return argv;
}

void trim_trailing_whitespace(char *str) {
    size_t n = strlen(str);
    while (n > 0 && isspace((unsigned char)str[n - 1])) {
        str[n - 1] = '\0';
        n--;
    }
}

void add_to_history(vector *history, const char *command) {
    vector_push_back(history, (void *)command);
}

//Run on -h
void load_history(const char *history_filename, vector *history) {
    FILE *fp = fopen(history_filename, "r");
    if (fp == NULL) {
        print_history_file_error();
        return;
    }
    
    char line[MAX_CMD_LEN];
    while (fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        char *command = strdup(line);
        vector_push_back(history, command);
    }
    fclose(fp);
}

//Run on -h
void update_history_file(const char *history_filename, vector *history) {
    // KEEP OPTION ON WRITE, OR ELSE DUPLICATES HISTORY
    FILE *fp = fopen(history_filename, "w");
    if (fp == NULL) {
        print_history_file_error();
        return;
    }

    for(size_t i = 0; i < vector_size(history); i++) {
        fprintf(fp, "%s\n", (char *)vector_get(history, i));
    }
    fclose(fp);
}

void clean_up(vector* history, vector* active_processes) {
    vector_destroy(history);
    vector_destroy(active_processes);
}

void destroy_args(char **argv) {
    for(size_t i = 0; argv[i] != NULL; i++)
        free(argv[i]);
    free(argv);
}

void int_handler(int signal) {
    (void)signal;
}

void flush() {
    fflush(stdout);
    fflush(stderr);
}

process *find_process(vector *active_processes, pid_t pid) {
    for (size_t i = 0; i < vector_size(active_processes); i++) {
        process *proc = (process *)vector_get(active_processes, i);
        if (proc->pid == pid) {
            return proc;
        }
    }
    return NULL;
}

void remove_process(vector* active_processes, pid_t pid) {
    for (size_t i = 0; i < vector_size(active_processes); i++) {
        process *proc = (process *)vector_get(active_processes, i);
        if (proc->pid == pid) {
            vector_erase(active_processes, i);
            return;
        }
    }
}

process_info *get_process_info(pid_t pid, const char *command) {
    char stat_path[PATH_MAX];
    snprintf(stat_path, sizeof(stat_path), "/proc/%d/stat", pid);
    FILE *fp = fopen(stat_path, "r");
    if (!fp) {
        // If we can’t open the file, the process might have ended.
        return NULL;
    }
    
    char stat_line[1024];
    if (!fgets(stat_line, sizeof(stat_line), fp)) {
        fclose(fp);
        return NULL;
    }
    fclose(fp);

    int parsed_pid;
    char comm_buf[256];
    char state;
    unsigned long utime, stime, vsize;
    long num_threads;
    unsigned long long starttime;
    int n = sscanf(stat_line,
        "%d (%255[^)]) %c %*d %*d %*d %*d %*d %*u %*lu %*lu %*lu %*lu %lu %lu %*ld %*ld %*ld %*ld %ld %*ld %llu %lu",
        &parsed_pid, comm_buf, &state, &utime, &stime, &num_threads, &starttime, &vsize);
    if (n < 8) {
        return NULL;
    }

    // Convert virtual size from bytes to kilobytes.
    vsize = vsize / 1024;

    // Get clock ticks per second.
    long clk_tck = sysconf(_SC_CLK_TCK);
    if (clk_tck <= 0) {
        clk_tck = 100;  // fallback value (usually 100 on Linux)
    }
    
    // Calculate total CPU time (in seconds) as the sum of utime and stime.
    unsigned long total_ticks = utime + stime;
    unsigned long cpu_seconds = total_ticks / clk_tck;

    // Read boot time and calculate the process’s start time (in seconds since the Epoch).
    long btime = get_boot_time();
    time_t proc_start = btime + (starttime / clk_tck);

    // Format the start time as HH:MM.
    char start_buf[16];
    struct tm *start_tm = localtime(&proc_start);
    time_struct_to_string(start_buf, sizeof(start_buf), start_tm);

    // Format the total CPU time as M:SS.
    size_t minutes = cpu_seconds / 60;
    size_t seconds = cpu_seconds % 60;
    char time_buf[16];
    execution_time_to_string(time_buf, sizeof(time_buf), minutes, seconds);

    // Allocate and populate the process_info structure.
    process_info *pinfo = malloc(sizeof(process_info));
    if (!pinfo)
        return NULL;
    pinfo->pid = parsed_pid;
    pinfo->nthreads = num_threads;
    pinfo->vsize = vsize;
    pinfo->state = state;
    pinfo->start_str = strdup(start_buf);
    pinfo->time_str = strdup(time_buf);
    pinfo->command = strdup(command);
    
    return pinfo;
}

long get_boot_time(void) {
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp) return 0;
    char line[256];
    long btime = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "btime", 5) == 0) {
            sscanf(line, "btime %ld", &btime);
            break;
        }
    }
    fclose(fp);
    return btime;
}


// Vectors
void *process_copy_constructor(void *element) {
    if (!element) return NULL;
    process *proc = (process *)element;
    process *new_proc = malloc(sizeof(process));
    if (!new_proc)
        return NULL;
    new_proc->pid = proc->pid;
    // Duplicate the command string if it exists.
    new_proc->command = proc->command ? strdup(proc->command) : NULL;
    return new_proc;
}

void process_destructor(void *element) {
    if (!element)
        return;
    process *proc = (process *)element;
    if (proc->command)
        free(proc->command);
    free(proc);
}

void *process_default_constructor(void) {
    process *proc = malloc(sizeof(process));
    if (!proc)
        return NULL;
    proc->command = NULL;
    proc->pid = 0;
    return proc;
}

vector *process_vector_create(void) {
    return vector_create(process_copy_constructor, process_destructor, process_default_constructor);
}

void destroy_info(process_info *info) {
    free(info->start_str);
    free(info->time_str);
    free(info->command);
    free(info);
}