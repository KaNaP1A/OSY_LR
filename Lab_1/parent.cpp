#include <unistd.h>
#include <sys/types.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>
#include <vector>

extern char **environ;

int readFileName(std::vector<char>& fileName){
    fileName.clear();

    while(true){
        char c;
        ssize_t n = read(STDIN_FILENO, &c, 1);
        if(n == -1) {
            if(errno == EINTR) continue;
            return -1;
        }
        if (n == 0 || c == '\n') break;
        if (c == '\0') return -1;

        fileName.push_back(c);
    }

    if(fileName.empty()) return -1;
    fileName.push_back('\0');
    return 0;
    
}

int writeAll(int fd, const char* buffer, ssize_t size){
    ssize_t writeB = 0;
    while(writeB < size){
        ssize_t n = write(fd, buffer + writeB, size - writeB);

        if(n == -1){
            if(errno == EINTR) continue;
            return -1;
        }

        if(n == 0) return -1;

        writeB += n;
    }
    return 0;
}

int readResult(int fd){
    std::vector<char> buffer(128);

    while(true){
        ssize_t n = read(fd, buffer.data(), buffer.size());

        if(n == -1){
            if(errno == EINTR) continue;
            return -1;
        }
        if(n == 0) return -1;
        
        if(writeAll(STDOUT_FILENO, buffer.data(), n) == -1) return -1;
        if(buffer[n - 1] == '\n') return 0;
    }
}

int main(){
    std::vector<char> fileName;
    if(readFileName(fileName) == -1){
        return 1;
    }
    
    int pipe1[2];
    int pipe2[2];

    if (pipe(pipe1) == -1) {
        _exit(1);
    }

    if(pipe(pipe2) == -1){
        close(pipe1[0]);
        close(pipe1[1]);
        _exit(1);
    }

    pid_t pid = fork();
    if (pid < 0){
        close(pipe1[0]);
        close(pipe1[1]);
        close(pipe2[0]);
        close(pipe2[1]);
        _exit(1);
    }

    else if (pid == 0){
        close(pipe1[1]);
        close(pipe2[0]);

        if(dup2(pipe1[0], STDIN_FILENO) == -1){
            _exit(1);
        }

        if(dup2(pipe2[1], STDOUT_FILENO) == -1){
            _exit(1);
        }

        close(pipe1[0]);
        close(pipe2[1]);

        std::vector<char*> args = {
            (char*)"./child",
            fileName.data(), 
            nullptr
        };
        
        execve("./child", args.data(), environ);
        _exit(1);
    }
    else{
        close(pipe1[0]);
        close(pipe2[1]);

        std::vector<char> buffer(128);
        std::vector<char> line;
        bool failed = false;

        struct sigaction action = {};
        action.sa_handler = SIG_IGN;
        
        if(sigemptyset(&action.sa_mask) == - 1 || sigaction(SIGPIPE, &action, nullptr)) failed = true;

        while(!failed){
            ssize_t n = read(STDIN_FILENO, buffer.data(), buffer.size());

            if(n == -1){
                if (errno == EINTR) continue;
                failed = true;
                break;
            }
            
            if (n == 0) break;

            for(ssize_t i = 0; i < n; i++){
                line.push_back(buffer[i]);

                if(buffer[i] == '\n'){
                    if((writeAll(pipe1[1], line.data(), line.size()) == -1) || readResult(pipe2[0]) == -1){
                        failed = true;
                        break;
                    }
                    line.clear();
                }
            }
        }

        if(!failed && !line.empty()){
            line.push_back('\n');
            
            if(writeAll(pipe1[1], line.data(), line.size()) == -1 || readResult(pipe2[0]) == -1){
                failed = true;
            }
        }

        close(pipe1[1]);
        close(pipe2[0]);

        int status;
        if (waitpid(pid, &status, 0) == -1) {
            return 1;
        }

        if(failed || !WIFEXITED(status) || WEXITSTATUS(status) != 0){
            return 1;
        }

        return 0;
    }
}
