#include <unistd.h>
#include <fcntl.h>
#include <limits.h>
#include <vector>
#include <errno.h>

const int READ_SIZE = 128;

int writeAll(int fd, const char *buffer, ssize_t size){
    ssize_t written = 0;
    while(written < size){
        ssize_t n = write(fd, buffer + written, size - written);

        if(n == -1){
            if(errno == EINTR) continue;
            return -1;
        }

        if(n == 0) return -1;

        written += n;
    }

    return 0;
}

int floatToString(float value, char* result){
    int pos = 0;

    if (value < 0){
        result[pos++] = '-';
        value = -value;
    }

    if(value != value || value >= (float)LLONG_MAX) return -1;

    long long whole = (long long)value;
    int frac = (int)((value - (float)whole) * 10000 + 0.5f);

    if (frac == 10000){
        whole++;
        frac = 0;
    }

    std::vector<char> digits;

    do{
        digits.push_back('0' + whole % 10);
        whole /= 10;
    }while(whole > 0);

    while(!digits.empty()){
        result[pos++] = digits.back();
        digits.pop_back();
    }

    result[pos++] = '.';

    int divider = 1000;
    for(int i = 0; i < 4; i++){
        result[pos++] = '0' + frac / divider;
        frac %= divider;
        divider /= 10;
    }

    result[pos++] = '\n';
    return pos;
}

int processLine(char* buffer, ssize_t n, int fileFd){
    ssize_t i = 0;
    float sum = 0;

    while(i < n){
        while (i < n && (buffer[i] == ' ' || buffer[i] == '\t')) i++;

        if (i >= n || buffer[i] == '\n') break;

        int sign = 1;
        if(buffer[i] == '-' || buffer[i] == '+'){
            if(buffer[i] == '-') sign = -1;
            i++;
        }

        double num = 0;
        bool hasDig = false;
        while (i < n && buffer[i] >= '0' && buffer[i] <= '9'){
            num = num * 10 + (buffer[i] - '0');
            hasDig = true;
            i++;
        }

        if (i < n && buffer[i] == '.'){
            i++;

            double k = 0.1f;
            while(i < n && buffer[i] >= '0' && buffer[i] <= '9'){
                num += (buffer[i] - '0') * k;
                k *= 0.1f;
                hasDig = true;
                i++;
            }
        }

        if(!hasDig) return -1;
        if(i < n){
            if(buffer[i] != ' ' && buffer[i] != '\n' && buffer[i] != '\t') return -1;
        }

        sum += num * sign;
    }

    std::vector<char> result(128);
    int resSize = floatToString(sum, result.data());
    if(resSize == -1) return -1;

    if(writeAll(fileFd, result.data(), resSize) == -1) return -1;
    if(writeAll(STDOUT_FILENO, result.data(), resSize) == -1) return -1;

    return 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        return 1;
    }
    int fileFd = open( argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);

    if (fileFd == -1) {
        return 1;
    }

    std::vector<char> readBuffer(READ_SIZE);
    std::vector<char> line;
    
    while(true){
        ssize_t n = read(STDIN_FILENO, readBuffer.data(), readBuffer.size());
        if (n < 0){
            close(fileFd);
            return 1;
        }

        if (n == 0) break;
        
        for(ssize_t i = 0; i < n; i++){
            char c = readBuffer[i];
            line.push_back(c);

            if (c == '\n'){
                if (processLine(line.data(), line.size(), fileFd) == -1){
                    close(fileFd);
                    return 1;
                }
                
                line.clear();
            }
        }
    }

    if(!line.empty()){
        if(processLine(line.data(), line.size(), fileFd) == -1){
            close(fileFd);
            return 1;
        }
    }

    close(fileFd);
}