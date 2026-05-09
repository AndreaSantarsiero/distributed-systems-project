#include "common/utils/logger.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

namespace chat {

Logger::Logger(LogLevel lvl) 
: lvl_(lvl) {}

std::shared_ptr<Logger> Logger::instance_ = nullptr;

Logger& Logger::get_or(LogLevel lvl) {
    if(instance_ == nullptr) {
        instance_ = std::shared_ptr<Logger>(new Logger(lvl));
    }
    return *instance_.get();
}

void Logger::log(LogLevel lvl, std::string_view msg, std::string_view context){
    if(lvl < lvl_) return;
    std::lock_guard<std::mutex> lck(mx_);
    std::stringstream output;
    
    std::string level_str;
    switch(lvl) {
        case LogLevel::DEBUG: level_str = "DEBUG"; break;
        case LogLevel::INFO:  level_str = "INFO"; break;
        case LogLevel::WARN:  level_str = "WARN"; break;
        case LogLevel::ERROR: level_str = "ERROR"; break;
        case LogLevel::FATAL: level_str = "FATAL"; break;
    }

    if(context.empty()){
        output << "[" << level_str << "] " << msg << "\n";
    } else {
        output << "[" << level_str << " - " << context << "] " << msg << "\n";
    }
    std::string final_message = output.str();
    std::cout << final_message;
    std::cout.flush();
    if(log_file_.is_open()) {
        log_file_ << final_message;
        log_file_.flush();
    }
    recent_logs_.push_back({lvl, std::string(context), std::string(msg)});
    if(recent_logs_.size() > MAX_RECENT)
        recent_logs_.pop_front();
}

std::vector<LogEntry> Logger::get_recent_logs() const {
    std::lock_guard<std::mutex> lck(mx_);
    return {recent_logs_.begin(), recent_logs_.end()};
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

void Logger::close() {
    instance_ = nullptr;
}

} //namespace chat