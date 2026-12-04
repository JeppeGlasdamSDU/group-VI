#include "scan_reader.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

static constexpr double MinDistanceFront = 0.25; // Activation distance in meters for the front
static constexpr double MindistanceSide = 0.45; // Activation distánce in meters for the sides of the lidar

ScanReader::ScanReader(bool log_output)
    : Node("scan_reader"), log_output_(log_output)
{
    declare_parameter<double>("min_distance_front", MinDistanceFront);
    declare_parameter<double>("min_distance_side", MindistanceSide);

    sub_ = create_subscription<sensor_msgs::msg::LaserScan>(
        "/scan", rclcpp::SensorDataQoS(),
        std::bind(&ScanReader::scan_callback, this, std::placeholders::_1));
}

std::string ScanReader::obstacle() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return obstacle_;
}

double ScanReader::sector_min(
    const sensor_msgs::msg::LaserScan& scan, double from_deg, double to_deg) const
{
    constexpr double PI = 3.14159265358979323846; // Made own pi since M_pi didint work

    double best = std::numeric_limits<double>::infinity();
    
    for (double deg = from_deg; deg <= to_deg; deg += 1.0)
    {
        // Wrap the angle into [angle_min, angle_min + 2pi), so this works whether the scan starts at 0 or at -pi.
        double a = deg * PI / 180.0;
        a = scan.angle_min +
            std::fmod(std::fmod(a - scan.angle_min, 2 * PI) + 2 * PI, 2 * PI);

        int i = static_cast<int>(std::round((a - scan.angle_min) / scan.angle_increment));
        if (i < 0 || i >= static_cast<int>(scan.ranges.size())) continue;

        float r = scan.ranges[i];
        if (std::isfinite(r) && r >= scan.range_min && r <= scan.range_max)
            best = std::min(best, static_cast<double>(r));
    }
    return best;  // inf = no valid reading in this sector
}

void ScanReader::scan_callback(const sensor_msgs::msg::LaserScan::ConstSharedPtr msg)
{
    // Read each time, so "ros2 param set" takes effect immediately.
    const double min_distance_front = get_parameter("min_distance_front").as_double();
    const double min_distance_side = get_parameter("min_distance_side").as_double();

    // inf is never < min_distance, so a sector with no valid reading is not reported as blocked.
    const bool front_blocked = sector_min(*msg, -20, 20) < min_distance_front;
    const bool left_blocked = sector_min(*msg, 70, 110) < min_distance_side;
    const bool right_blocked = sector_min(*msg, -110, -70) < min_distance_side;

    std::string result;
    if (front_blocked) result = "F";
    else if (left_blocked) result = "L";
    else if (right_blocked) result = "R";

    {
        std::lock_guard<std::mutex> lock(mutex_);
        obstacle_ = result;
    }

    if (log_output_)
    {
        RCLCPP_INFO_THROTTLE(get_logger(), *get_clock(), 1000,
            "obstacle: %s", result.empty() ? "none" : result.c_str());
    }
}
