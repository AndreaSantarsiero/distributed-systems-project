#include "logger.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace chat {

constexpr LogLevel::LogLevel(Level lvl) 
: lvl_(lvl) {}

constexpr LogLevel::operator Level() {
    return lvl_;
}

constexpr LogLevel::operator std::string() const {
    switch(lvl_) {
        case DEBUG: return "[DEBUG] ";
        case INFO: return "[INFO] ";
        case WARN: return "[WARN] ";
        case ERROR: return "[ERROR] ";
        case FATAL: return "[FATAL] ";
    }
}

Logger::Logger(LogLevel lvl) 
: lvl_(lvl) {}

Logger& Logger::get_or(LogLevel lvl) {
    if(instance_) {
        if(instance_->lvl_ != lvl) instance_->set_lvl(lvl);
    }
    else instance_ = new Logger(lvl);
    return *instance_;
}

void Logger::log(LogLevel lvl, std::string_view msg){
    if(lvl < lvl_) return;
    std::lock_guard<std::mutex> lck(mx_);
    std::stringstream output;
    output << lvl;
    output << msg;
    std::cout << output.rdbuf();
    if(log_file_.is_open()) {
        log_file_ << output.rdbuf();
    }
}

void Logger::set_log_file(std::string file_path) {
    std::lock_guard<std::mutex> lck(mx_);
    if(std::filesystem::exists(file_path) && !std::filesystem::is_regular_file(file_path)) {
        log(LogLevel::Level::ERROR, "Attempted to set log file, but file path was invalid.");
        return;
    }
    if(log_file_.is_open()) {
        log_file_.flush();
        log_file_.close();
    }
    auto path_location = std::filesystem::path(file_path);
    std::filesystem::create_directory(path_location.parent_path());
    log_file_ = std::ofstream(file_path);
    if(log_file_.bad()) {
        log(LogLevel::ERROR, "Attempted to open log file stream, but failed.");
        log_file_ = std::ofstream();
        return;
    }
}

void Logger::set_lvl(LogLevel lvl) {
    lvl_ = lvl;
}

int fun() {
    Logger::get_or().log(LogLevel::ERROR, "Aa");
    return -1;
}


} //namespace chat