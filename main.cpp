#include <iostream>
#include <unistd.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <signal.h>
#include <sys/wait.h>
#include <cerrno>

using namespace std;

int f(int x) {
    sleep(5);
    return 0;
}
int g(int x) {
    return 1;
}

struct msg_buffer {
    long msg_type;
    int value;
    int source;
};

pid_t pid_f = -1, pid_g = -1;
int msgid = -1;
bool prompt_flag = false;

void sigalrm_handler(int signum) {
    prompt_flag = true;
}

void cleanup() {
    if (pid_f > 0) kill(pid_f, SIGKILL);
    if (pid_g > 0) kill(pid_g, SIGKILL);
    if (msgid != -1) msgctl(msgid, IPC_RMID, NULL);
}

int main() {
    int x;
    cout << "Введіть аргумент x: ";
    cin >> x;

    msgid = msgget(IPC_PRIVATE, 0666 | IPC_CREAT);
    if (msgid == -1) {
        cerr << "Помилка створення черги повідомлень." << endl;
        return 1;
    }

    pid_f = fork();
    if (pid_f == 0) {
        int res = f(x);
        msg_buffer msg;
        msg.msg_type = 1;
        msg.value = res;
        msg.source = 1;
        msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), 0);
        exit(0);
    }

    pid_g = fork();
    if (pid_g == 0) {
        int res = g(x);
        msg_buffer msg;
        msg.msg_type = 1;
        msg.value = res;
        msg.source = 2;
        msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), 0);
        exit(0);
    }

    signal(SIGALRM, sigalrm_handler);
    alarm(10);

    int results_received = 0;
    bool f_done = false, g_done = false;
    int f_val = 0, g_val = 0;

    cout << "Початок обчислення f(" << x << ") || g(" << x << ")..." << endl;

    while (results_received < 2) {
        msg_buffer message;

        if (msgrcv(msgid, &message, sizeof(message) - sizeof(long), 1, 0) == -1) {
            if (errno == EINTR && prompt_flag) {
                prompt_flag = false;
                cout << "\n[Увага] Минуло 10 секунд. Оберіть дію:\n"
                     << "1) продовжити обчислення\n"
                     << "2) припинити\n"
                     << "3) продовжити, не перепитуючи більше\n"
                     << "Вибір: ";
                
                int choice;
                cin >> choice;
                
                if (choice == 2) {
                    cout << "Обчислення припинено користувачем." << endl;
                    cleanup();
                    return 0;
                } else if (choice == 3) {
                    alarm(0);
                } else {
                    alarm(10);
                }
                continue;
            } else {
                cerr << "Помилка отримання повідомлення." << endl;
                break;
            }
        }

        if (message.source == 1) {
            f_done = true;
            f_val = message.value;
            cout << "Отримано результат f(x) = " << f_val << endl;
        } else if (message.source == 2) {
            g_done = true;
            g_val = message.value;
            cout << "Отримано результат g(x) = " << g_val << endl;
        }
        results_received++;

        if (message.value != 0) {
            cout << "Кінцевий результат: 1 (true) [Ліниве обчислення]" << endl;
            cleanup();
            return 0;
        }
    }

    cout << "Кінцевий результат: 0 (false)" << endl;
    cleanup();
    return 0;
}
