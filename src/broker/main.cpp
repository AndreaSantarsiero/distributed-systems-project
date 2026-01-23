#include <iostream>
#include "protocol/chat.hpp"
#include "protocol/codex.hpp"
#include "utils/time.hpp"



int main(int argc, char* argv[]) {

    uint64_t now = utils::time::now_ms();
    std::cout << "Current UTC time (ms): " << now << std::endl;
    utils::time::LocalTime local_time = utils::time::to_local_time(now);
    std::cout << "Current local time: " << local_time.hour << ":" << local_time.minute << std::endl;


    return 0;
}