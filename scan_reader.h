#pragma once

#ifndef SCAN_READER_H
#define SCAN_READER_H
#include <mutex>
#include <string>
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

class ScanReader : public rclcpp::Node
{
public:
    // log_output: print the current obstacle string once a second
    explicit ScanReader(bool log_output = true);

    // Where an obstacle is, from the most recent scan:
    //   ""  = nothing blocked, "F" = front, "L" = left, "R" = right. If more than one sector is blocked, only the highest priority is F, then L, then R.
    std::string obstacle() const;

private:
    double sector_min(
        const sensor_msgs::msg::LaserScan& scan, double from_deg, double to_deg) const;
    void scan_callback(const sensor_msgs::msg::LaserScan::ConstSharedPtr msg);
    rclcpp::Subscription<sensor_msgs::msg::LaserScan>::SharedPtr sub_;
    bool log_output_;
    mutable std::mutex mutex_;
    std::string obstacle_;
};

#endif
