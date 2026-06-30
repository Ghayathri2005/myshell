# Mini Shell (myshell) — Custom Command-Line Interpreter in C

A lightweight Unix shell built from scratch in C, demonstrating core OS concepts:
process creation, I/O redirection, piping, and process management.

## Features
- **Command execution** via `fork()` + `execvp()`
- **Built-in commands**: `cd`, `exit`, `history`
- **I/O redirection**: `>` (overwrite), `>>` (append), `<` (input)
- **Pipes**: chain multiple commands, e.g. `ls -l | grep .c | wc -l`
- **Background execution**: run commands with `&` (e.g. `sleep 5 &`)
- **Command history**: tracks last 100 commands, view with `history`
- **Dynamic prompt** showing current working directory

## Build & Run
```bash
gcc -o myshell shell.c -Wall
./myshell
```

## Example Usage
```
myshell:/home/user$ echo Hello World
Hello World
myshell:/home/user$ ls | grep .c
shell.c
myshell:/home/user$ cat shell.c | wc -l > output.txt
myshell:/home/user$ sleep 10 &
[background pid 4521]
myshell:/home/user$ history
1  echo Hello World
2  ls | grep .c
myshell:/home/user$ exit
```

## Concepts Demonstrated
- Process creation and management (`fork`, `exec`, `wait`)
- File descriptor manipulation (`dup2`, `open`, `close`)
- Inter-process communication via pipes
- Parsing and tokenizing shell input
- Signal/process lifecycle handling

## Possible Extensions (good talking points for interviews)
- Add support for environment variable expansion (`$VAR`)
- Add job control (`fg`, `bg`, `jobs`)
- Add wildcard/globbing support
- Add signal handling for Ctrl+C without killing the shell itself
- Persist history to a `.myshell_history` file across sessions

## Resume Bullet (suggested)
"Built a Unix shell in C supporting process execution, I/O redirection, pipes,
and background job handling using fork/exec/wait and file descriptor
manipulation — strengthening understanding of OS process management."
