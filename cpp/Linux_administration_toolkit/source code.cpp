#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <filesystem>
#include <iomanip>
#include <ctime>
#include <limits>
#include <cstring>
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <fcntl.h>

namespace fs = std::filesystem;
using namespace std;

const fs::path WORK_DIR = fs::current_path();
const string LOG_FILE = "toolkit.log";

string timestamp() {
    time_t now = time(nullptr);
    tm *local = localtime(&now);
    char buffer[80];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", local);
    return string(buffer);
}

void logOperation(const string& message) {
    ofstream log(WORK_DIR / LOG_FILE, ios::app);
    if (log) {
        log << "[" << timestamp() << "] " << message << "\n";
    }
}

bool safePath(const string& name, fs::path& result) {
    if (name.empty()) return false;
    fs::path p(name);
    if (p.is_absolute()) return false;
    for (const auto& part : p) {
        if (part == "..") return false;
    }
    error_code ec;
    fs::path resolved = fs::weakly_canonical(WORK_DIR / p, ec);
    if (ec) {
        resolved = (WORK_DIR / p).lexically_normal();
    }
    string base = WORK_DIR.lexically_normal().string();
    string target = resolved.string();
    if (!base.empty() && base.back() != '/') base += '/';
    if (target.back() == '/') target.pop_back();
    string baseNoSlash = base.substr(0, base.size() - 1);
    if (target != baseNoSlash && target.rfind(base, 0) != 0) {
        return false;
    }
    result = resolved;
    return true;
}

string runCommand(const string& command) {
    string output;
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) return "Unable to execute command.\n";
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe)) {
        output += buffer;
    }
    pclose(pipe);
    return output;
}

int readInt(const string& prompt, int minVal, int maxVal) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) {
            cin.clear();
            continue;
        }
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == string::npos) {
            cout << "Invalid input. Enter a number from " << minVal << " to " << maxVal << ".\n";
            continue;
        }
        size_t end = line.find_last_not_of(" \t\r\n");
        string token = line.substr(start, end - start + 1);

        size_t idx = 0;
        if (token[0] == '-' || token[0] == '+') {
            if (token.size() == 1) {
                cout << "Invalid input. Enter a number from " << minVal << " to " << maxVal << ".\n";
                continue;
            }
            idx = 1;
        }
        bool digitsOnly = true;
        for (; idx < token.size(); ++idx) {
            if (!isdigit(static_cast<unsigned char>(token[idx]))) {
                digitsOnly = false;
                break;
            }
        }
        if (!digitsOnly) {
            cout << "Invalid input. Non-numeric input is not allowed. Enter a number from "
                 << minVal << " to " << maxVal << ".\n";
            continue;
        }

        try {
            long value = stol(token);
            if (value < minVal || value > maxVal) {
                cout << "Invalid choice. Enter a number from " << minVal << " to " << maxVal << ".\n";
                continue;
            }
            return static_cast<int>(value);
        } catch (...) {
            cout << "Invalid number. Enter a number from " << minVal << " to " << maxVal << ".\n";
        }
    }
}

string readLine(const string& prompt) {
    cout << prompt;
    string value;
    if (!getline(cin, value)) {
        cin.clear();
        return "";
    }
    return value;
}

bool fileExists(const fs::path& p) {
    error_code ec;
    return fs::exists(p, ec);
}

// Module 1: System Information and Monitoring
void systemInformation() {
    cout << "\n-------- SYSTEM INFORMATION --------\n";
    cout << "Username: " << runCommand("whoami");
    cout << "Operating System: " << runCommand("uname -s -r");
    cout << "Current Date and Time: " << runCommand("date");
    cout << "\nCPU Information:\n" << runCommand("lscpu | head -n 12");
    cout << "\nMemory Usage:\n" << runCommand("free -h");
    cout << "\nDisk Usage:\n" << runCommand("df -h .");
    cout << "\nSystem Uptime:\n" << runCommand("uptime -p");
    cout << "\nSystem information displayed successfully!\n";
    logOperation("Displayed system information");
}

// Module 2: Process Monitoring and Management
void processMonitoring() {
    while (true) {
        cout << "\n-------- PROCESS MONITORING --------\n"
             << "1. Display Running Processes\n"
             << "2. Search for a Process\n"
             << "3. Terminate a Process\n"
             << "4. Back to Main Menu\n";
        int choice = readInt("Enter choice: ", 1, 4);
        if (choice == 4) return;

        if (choice == 1) {
            cout << runCommand("ps -eo pid,ppid,stat,comm --sort=pid | head -n 40");
            logOperation("Displayed running processes");
        } else if (choice == 2) {
            string name = readLine("Enter process name: ");
            if (name.empty() || name.find_first_of(" ;&|`$<>\\\"'") != string::npos) {
                cout << "Invalid process name.\n";
                continue;
            }
            string result = runCommand("pgrep -a -f -- '" + name + "'");
            if (result.empty()) {
                cout << "Process '" << name << "' not found.\n";
            } else {
                cout << "Process Found!\n" << result;
            }
            logOperation("Searched for process: " + name);
        } else if (choice == 3) {
            int pid = readInt("Enter Process ID (PID) to terminate: ", 1, 4194304);
            if (pid == getpid() || pid == getppid()) {
                cout << "Refusing to terminate current or parent shell process (PID " << pid << ").\n";
                continue;
            }
            if (kill(pid, 0) != 0) {
                if (errno == ESRCH) {
                    cout << "Process with PID " << pid << " does not exist.\n";
                } else if (errno == EPERM) {
                    cout << "Cannot inspect/terminate PID " << pid << ": Permission denied.\n";
                } else {
                    cout << "Error checking PID " << pid << ": " << strerror(errno) << "\n";
                }
                continue;
            }
            if (kill(pid, SIGTERM) == 0) {
                cout << "Termination signal (SIGTERM) sent successfully to PID " << pid << ".\n";
            } else {
                cout << "Unable to terminate PID " << pid << ": " << strerror(errno) << "\n";
            }
            logOperation("Attempted to terminate PID " + to_string(pid));
        }
    }
}

// Module 3: File and Directory Management
void fileManagement() {
    while (true) {
        cout << "\n-------- FILE MANAGEMENT --------\n"
             << "1. Create File\n"
             << "2. Create Directory\n"
             << "3. Copy File\n"
             << "4. Rename/Move File\n"
             << "5. Delete File\n"
             << "6. List Files\n"
             << "7. Display File Information\n"
             << "8. Back to Main Menu\n";
        int choice = readInt("Enter choice: ", 1, 8);
        if (choice == 8) return;

        string name, name2;
        fs::path p, p2;
        try {
            if (choice == 1) {
                name = readLine("Enter file name: ");
                if (!safePath(name, p)) { cout << "Invalid or restricted path.\n"; continue; }
                if (fileExists(p)) { cout << "Error: File '" << name << "' already exists.\n"; continue; }
                ofstream out(p);
                if (!out) { cout << "Error: Could not create file '" << name << "'.\n"; }
                else {
                    out << "Created by Linux System Administration Toolkit.\n";
                    cout << "File created successfully!\n";
                    logOperation("Created file " + name);
                }
            } else if (choice == 2) {
                name = readLine("Enter directory name: ");
                if (!safePath(name, p)) { cout << "Invalid or restricted path.\n"; continue; }
                if (fileExists(p)) { cout << "Error: Directory or file '" << name << "' already exists.\n"; continue; }
                if (fs::create_directories(p)) {
                    cout << "Directory created successfully!\n";
                    logOperation("Created directory " + name);
                } else {
                    cout << "Error: Could not create directory '" << name << "'.\n";
                }
            } else if (choice == 3) {
                name = readLine("Enter source file name: ");
                name2 = readLine("Enter destination file name: ");
                if (!safePath(name, p) || !safePath(name2, p2)) { cout << "Invalid or restricted path.\n"; continue; }
                if (!fileExists(p) || !fs::is_regular_file(p)) { cout << "Error: Source file '" << name << "' does not exist.\n"; continue; }
                if (fileExists(p2)) { cout << "Error: Destination '" << name2 << "' already exists.\n"; continue; }
                fs::copy_file(p, p2);
                cout << "File copied successfully!\n";
                logOperation("Copied " + name + " to " + name2);
            } else if (choice == 4) {
                name = readLine("Enter existing file/directory name: ");
                name2 = readLine("Enter new file/directory name: ");
                if (!safePath(name, p) || !safePath(name2, p2)) { cout << "Invalid or restricted path.\n"; continue; }
                if (!fileExists(p)) { cout << "Error: '" << name << "' does not exist.\n"; continue; }
                if (fileExists(p2)) { cout << "Error: Target '" << name2 << "' already exists.\n"; continue; }
                fs::rename(p, p2);
                cout << "Renamed/moved successfully!\n";
                logOperation("Renamed/moved " + name + " to " + name2);
            } else if (choice == 5) {
                name = readLine("Enter file name to delete: ");
                if (!safePath(name, p)) { cout << "Invalid or restricted path.\n"; continue; }
                if (!fileExists(p)) { cout << "Error: File '" << name << "' does not exist.\n"; continue; }
                if (fs::is_directory(p)) { cout << "Error: '" << name << "' is a directory, not a regular file.\n"; continue; }
                fs::remove(p);
                cout << "File deleted successfully!\n";
                logOperation("Deleted file " + name);
            } else if (choice == 6) {
                cout << runCommand("ls -la -- .");
                logOperation("Listed directory contents");
            } else if (choice == 7) {
                name = readLine("Enter file name: ");
                if (!safePath(name, p) || !fileExists(p)) { cout << "Error: Invalid path or file does not exist.\n"; continue; }
                cout << runCommand("stat -- '" + p.string() + "'");
                logOperation("Displayed file information for " + name);
            }
        } catch (const fs::filesystem_error& e) {
            cout << "File operation failed: " << e.what() << "\n";
        }
    }
}

// Module 4: Process Creation Using fork()
void forkChildren() {
    cout << "\n-------- PROCESS CREATION (fork) --------\n";
    cout << "Creating child processes...\n";
    cout << "Parent PID: " << getpid() << "\n";
    cout.flush();

    vector<pid_t> children;
    for (int i = 1; i <= 2; ++i) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            continue;
        }
        if (pid == 0) {
            if (i == 1) {
                int sum = 0;
                for (int k = 1; k <= 100; ++k) sum += k;
                cout << "Child 1 PID: " << getpid() << " (Parent PID: " << getppid()
                     << ") -> Computed sum 1..100 = " << sum << "\n";
                cout << "Child 1: Task completed.\n";
            } else {
                long fact = 1;
                for (int k = 1; k <= 6; ++k) fact *= k;
                cout << "Child 2 PID: " << getpid() << " (Parent PID: " << getppid()
                     << ") -> Computed 6! = " << fact << "\n";
                cout << "Child 2: Task completed.\n";
            }
            cout.flush();
            _exit(0);
        } else {
            children.push_back(pid);
            cout << "Child " << i << " PID: " << pid << "\n";
        }
    }

    for (size_t i = 0; i < children.size(); ++i) {
        int status = 0;
        if (waitpid(children[i], &status, 0) > 0) {
            cout << "Parent: Child " << (i + 1) << " (PID " << children[i] << ") finished.\n";
        }
    }
    cout << "Parent: Both child processes completed.\n";
    logOperation("Created two child processes using fork() and waited with waitpid()");
}

// Module 5: Process Execution Using exec()
void execDemo() {
    cout << "\n-------- PROCESS EXECUTION (exec) --------\n";
    cout << "Before exec() call\n";
    cout << "Executing another program...\n";
    cout.flush();

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return;
    }
    if (pid == 0) {
        execlp("echo", "echo", "Hello from the executed program!", static_cast<char*>(nullptr));
        perror("exec failed"); // Runs only if execlp() fails
        _exit(127);
    }

    int status = 0;
    waitpid(pid, &status, 0);
    cout << "Execution completed.\n";
    cout << "\nWhy statements after a successful exec() do not execute:\n"
         << "A successful exec() call replaces the calling process's text (code), data,\n"
         << "heap, and stack segments with the new program image. Because the original\n"
         << "program instructions are overwritten, any code placed after exec() in that\n"
         << "process is never reached unless exec() fails and returns -1.\n";
    logOperation("Executed external program via execlp()");
}

// Module 6: Process Termination and Synchronization
void terminationSync() {
    cout << "\n-------- PROCESS TERMINATION AND SYNCHRONIZATION --------\n"
         << "1. wait() with exit(0)\n"
         << "2. waitpid() with exit(1)\n"
         << "3. Orphan process demonstration\n"
         << "4. Zombie process demonstration\n"
         << "5. Explanation: Normal Termination vs. Orphan vs. Zombie\n"
         << "6. Back to Main Menu\n";
    int choice = readInt("Enter choice: ", 1, 6);
    if (choice == 6) return;

    if (choice == 1 || choice == 2) {
        int code = (choice == 1) ? 0 : 1;
        cout << "Parent: Waiting for child...\n";
        cout.flush();

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return;
        }
        if (pid == 0) {
            cout << "Child: Performing task...\n";
            sleep(1);
            cout << "Child: Task completed.\n";
            cout << "Child: Terminating with exit(" << code << ").\n";
            cout.flush();
            exit(code);
        }

        int status = 0;
        if (choice == 1) {
            wait(&status);
        } else {
            waitpid(pid, &status, 0);
        }
        cout << "Parent: Child process finished.\n";
        if (WIFEXITED(status)) {
            cout << "Child Exit Status: " << WEXITSTATUS(status) << "\n";
        } else {
            cout << "Child did not terminate normally.\n";
        }
    } else if (choice == 3) {
        // Fork a temporary parent that exits early so the grandchild becomes an orphan
        pid_t tempParent = fork();
        if (tempParent < 0) {
            perror("fork");
            return;
        }
        if (tempParent == 0) {
            pid_t orphan = fork();
            if (orphan < 0) {
                perror("fork");
                _exit(1);
            }
            if (orphan == 0) {
                sleep(2);
                cout << "\n[Orphan Child] PID: " << getpid()
                     << ", New Parent PID (reparented to init/systemd): " << getppid() << "\n";
                cout.flush();
                _exit(0);
            }
            cout << "\n[Temporary Parent PID " << getpid()
                 << "] Exiting before child (PID " << orphan << ") finishes...\n";
            cout.flush();
            _exit(0);
        }
        waitpid(tempParent, nullptr, 0);
        sleep(3);
    } else if (choice == 4) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return;
        }
        if (pid == 0) {
            cout << "\n[Zombie Child] PID " << getpid() << " exiting immediately...\n";
            cout.flush();
            _exit(0);
        }
        sleep(1);
        cout << "Process state while child has exited and parent has not called waitpid() yet:\n";
        cout << runCommand("ps -o pid,ppid,stat,comm -p " + to_string(pid));
        int status = 0;
        waitpid(pid, &status, 0);
        cout << "Parent called waitpid(); zombie entry reaped (exit status: "
             << WEXITSTATUS(status) << ").\n";
    } else if (choice == 5) {
        cout << "\nProcess Termination Comparison:\n"
             << "- Normal Termination: Process completes execution and calls exit(status) or returns\n"
             << "  from main(), releasing resources and returning an exit code to its parent.\n"
             << "- Orphan Process: A child whose parent terminates first. The OS reparents it to\n"
             << "  PID 1 (init/systemd), which reaps it when the child finishes.\n"
             << "- Zombie Process: A child that has exited, keeping a process-table entry with its\n"
             << "  exit status until the parent collects it using wait() or waitpid().\n";
    }
    logOperation("Module 6 option " + to_string(choice) + " executed");
}

// Module 7: File Permissions Management
string permissionsString(mode_t mode) {
    string s;
    s += (mode & S_IRUSR) ? 'r' : '-';
    s += (mode & S_IWUSR) ? 'w' : '-';
    s += (mode & S_IXUSR) ? 'x' : '-';
    s += (mode & S_IRGRP) ? 'r' : '-';
    s += (mode & S_IWGRP) ? 'w' : '-';
    s += (mode & S_IXGRP) ? 'x' : '-';
    s += (mode & S_IROTH) ? 'r' : '-';
    s += (mode & S_IWOTH) ? 'w' : '-';
    s += (mode & S_IXOTH) ? 'x' : '-';
    return s;
}

void permissionManager() {
    cout << "\n-------- FILE PERMISSIONS --------\n";
    string name = readLine("Enter file name: ");
    fs::path p;
    if (!safePath(name, p) || !fileExists(p)) {
        cout << "Error: Invalid path or file '" << name << "' does not exist.\n";
        return;
    }

    struct stat st{};
    if (stat(p.c_str(), &st) != 0) {
        perror("stat");
        return;
    }

    cout << "Current Permissions: " << oct << (st.st_mode & 0777) << dec
         << " (" << permissionsString(st.st_mode) << ")\n";
    cout << "1. 755 (rwxr-xr-x)\n"
         << "2. 644 (rw-r--r--)\n"
         << "3. 700 (rwx------)\n"
         << "4. Custom octal digits (e.g., 600, 775)\n";
    int choice = readInt("Choose permission option: ", 1, 4);

    mode_t newMode = 0;
    if (choice == 1) newMode = 0755;
    else if (choice == 2) newMode = 0644;
    else if (choice == 3) newMode = 0700;
    else {
        string octStr = readLine("Enter 3-digit octal permissions (digits 0-7 only): ");
        if (octStr.size() != 3) {
            cout << "Error: Enter exactly 3 octal digits (0-7).\n";
            return;
        }
        for (char c : octStr) {
            if (c < '0' || c > '7') {
                cout << "Error: Invalid octal digit '" << c << "'.\n";
                return;
            }
        }
        newMode = static_cast<mode_t>(strtol(octStr.c_str(), nullptr, 8));
    }

    if (chmod(p.c_str(), newMode) != 0) {
        perror("chmod");
        cout << "Error: Failed to change permissions.\n";
    } else {
        struct stat updated{};
        stat(p.c_str(), &updated);
        cout << "Permissions updated successfully!\n";
        cout << "New Permissions: " << oct << (updated.st_mode & 0777) << dec
             << " (" << permissionsString(updated.st_mode) << ")\n";
        cout << "Explanation: r = read (4), w = write (2), x = execute (1) for Owner, Group, and Others.\n";
        logOperation("Changed permissions of " + name + " to octal mode");
    }
}

// Option 8: Additional Challenge Features & Integration Challenge
void advancedFeatures() {
    while (true) {
        cout << "\n-------- ADVANCED FEATURES --------\n"
             << "1. System Health Report\n"
             << "2. Permission Analyzer\n"
             << "3. Execution Log\n"
             << "4. Integration Challenge (Student File Processing System)\n"
             << "5. Multiple Child Management (3 Children + waitpid)\n"
             << "6. Back to Main Menu\n";
        int choice = readInt("Enter choice: ", 1, 6);
        if (choice == 6) return;

        if (choice == 1) {
            cout << "\n-------- SYSTEM HEALTH REPORT --------\n";
            cout << runCommand("lscpu | head -n 5")
                 << runCommand("free -h")
                 << runCommand("df -h .")
                 << runCommand("uptime -p");
            logOperation("Generated system health report");
        } else if (choice == 2) {
            string name = readLine("Enter file name: ");
            fs::path p;
            if (!safePath(name, p) || !fileExists(p)) {
                cout << "Error: Invalid path or file does not exist.\n";
                continue;
            }
            struct stat st{};
            if (stat(p.c_str(), &st) != 0) {
                perror("stat");
                continue;
            }
            mode_t m = st.st_mode;
            cout << "File: " << name << " (Octal: " << oct << (m & 0777) << dec << ")\n"
                 << "  Owner : Read=" << ((m & S_IRUSR) ? "Yes" : "No")
                 << ", Write=" << ((m & S_IWUSR) ? "Yes" : "No")
                 << ", Execute=" << ((m & S_IXUSR) ? "Yes" : "No") << "\n"
                 << "  Group : Read=" << ((m & S_IRGRP) ? "Yes" : "No")
                 << ", Write=" << ((m & S_IWGRP) ? "Yes" : "No")
                 << ", Execute=" << ((m & S_IXGRP) ? "Yes" : "No") << "\n"
                 << "  Others: Read=" << ((m & S_IROTH) ? "Yes" : "No")
                 << ", Write=" << ((m & S_IWOTH) ? "Yes" : "No")
                 << ", Execute=" << ((m & S_IXOTH) ? "Yes" : "No") << "\n";
            logOperation("Analyzed permissions of " + name);
        } else if (choice == 3) {
            cout << "\n-------- EXECUTION LOG --------\n";
            ifstream in(WORK_DIR / LOG_FILE);
            if (!in) {
                cout << "No log entries recorded yet.\n";
            } else {
                cout << in.rdbuf();
            }
        } else if (choice == 4) {
            cout << "\n-------- INTEGRATION CHALLENGE: STUDENT FILE PROCESSING SYSTEM --------\n";
            fs::path dir = WORK_DIR / "StudentRecords";
            fs::path student = dir / "student.txt";
            fs::path backupDir = WORK_DIR / "backup";
            fs::path backupFile = backupDir / "student.txt";
            try {
                if (!fileExists(dir)) fs::create_directories(dir);
                cout << "[1/8] Directory 'StudentRecords' ready.\n";

                ofstream out(student);
                out << "Student ID: 101\nName: Student Record\nCourse: Operating Systems\n";
                out.close();
                cout << "[2/8] File 'StudentRecords/student.txt' created.\n";

                if (chmod(student.c_str(), 0644) != 0) {
                    perror("chmod");
                    continue;
                }
                cout << "[3/8] File permission set to 644.\n";
                cout << "[4/8] Creating child process with fork()...\n";
                cout.flush();

                pid_t pid = fork();
                if (pid < 0) {
                    perror("fork");
                    continue;
                }
                if (pid == 0) {
                    cout << "[5/8] Child executing separate program via execlp()...\n";
                    cout.flush();
                    execlp("echo", "echo", "Integration Challenge: processed StudentRecords/student.txt",
                           static_cast<char*>(nullptr));
                    perror("execlp");
                    _exit(1);
                }

                int status = 0;
                waitpid(pid, &status, 0);
                cout << "[6/8] Parent finished waiting for child (PID " << pid << ") via waitpid().\n";

                if (WIFEXITED(status)) {
                    cout << "[7/8] Final child process status: Exited with code " << WEXITSTATUS(status) << "\n";
                } else {
                    cout << "[7/8] Final child process status: Abnormal termination\n";
                }

                if (!fileExists(backupDir)) fs::create_directories(backupDir);
                fs::copy_file(student, backupFile, fs::copy_options::overwrite_existing);
                cout << "[8/8] Backup created at 'backup/student.txt'.\n";
                cout << "Integration Challenge completed successfully!\n";
                logOperation("Completed Integration Challenge");
            } catch (const fs::filesystem_error& e) {
                cout << "Integration Challenge failed: " << e.what() << "\n";
            }
        } else if (choice == 5) {
            cout << "\n-------- MULTIPLE CHILD MANAGEMENT --------\n";
            vector<pid_t> kids;
            int codes[3] = {0, 1, 2};
            for (int i = 0; i < 3; ++i) {
                pid_t pid = fork();
                if (pid < 0) {
                    perror("fork");
                    continue;
                }
                if (pid == 0) {
                    sleep(1);
                    cout << "Child " << (i + 1) << " (PID " << getpid()
                         << ") exiting with status " << codes[i] << "\n";
                    cout.flush();
                    _exit(codes[i]);
                }
                kids.push_back(pid);
            }
            for (size_t i = 0; i < kids.size(); ++i) {
                int status = 0;
                waitpid(kids[i], &status, 0);
                if (WIFEXITED(status)) {
                    cout << "Parent recorded Child " << (i + 1) << " (PID " << kids[i]
                         << ") -> Exit Status: " << WEXITSTATUS(status) << "\n";
                }
            }
            logOperation("Managed 3 child processes with waitpid()");
        }
    }
}

void mainMenu() {
    while (true) {
        cout << "\n=====\n"
             << "LINUX SYSTEM ADMINISTRATION TOOLKIT\n"
             << "1. System Information\n"
             << "2. Process Monitoring\n"
             << "3. File and Directory Management\n"
             << "4. Process Creation (fork)\n"
             << "5. Process Execution (exec)\n"
             << "6. Process Termination and Synchronization\n"
             << "7. File Permissions Management\n"
             << "8. Advanced Features\n"
             << "9. Exit\n";
        int choice = readInt("Enter your choice: ", 1, 9);
        switch (choice) {
            case 1: systemInformation(); break;
            case 2: processMonitoring(); break;
            case 3: fileManagement(); break;
            case 4: forkChildren(); break;
            case 5: execDemo(); break;
            case 6: terminationSync(); break;
            case 7: permissionManager(); break;
            case 8: advancedFeatures(); break;
            case 9:
                logOperation("Exited application normally");
                cout << "Exiting Linux System Administration Toolkit. Goodbye!\n";
                return;
        }
    }
}

int main() {
    logOperation("Application started (PID " + to_string(getpid()) + ")");
    cout << "Working directory: " << WORK_DIR << "\n";
    cout << "File operations are restricted to this project working directory.\n";
    mainMenu();
    return 0;
}