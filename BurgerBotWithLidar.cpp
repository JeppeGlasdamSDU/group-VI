#include "BurgerBotWithLidar.h"
#include <chrono>
#include <memory>
#include <string>
#include <cmath>
#include <sstream>
#include <deque>
#include <fstream>
#include <iomanip>
#include <ctime>
#include "scan_reader.h"

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"
#include "geometry_msgs/msg/twist_stamped.hpp" // This jazzy robot uses TwistStamped, not Twist
#include "nav_msgs/msg/odometry.hpp" // To have /odom
#include "tf2_geometry_msgs/tf2_geometry_msgs.hpp" // it makes quaternion equations for us
#include "tf2/utils.h"

using namespace std::chrono_literals;

class BurgerBot : public rclcpp::Node
{
public:

    explicit BurgerBot(std::shared_ptr<ScanReader> scan_reader) : Node("burger_bot"), scan_reader_(scan_reader)
    {
        // publisher to drive straight
        publisher_ = this->create_publisher<geometry_msgs::msg::TwistStamped>("/cmd_vel", 10);

        // timer: Calls control_loop 10 times a second 
        timer_ = this->create_wall_timer(100ms, std::bind(&BurgerBot::control_loop, this));

        // subsriber that listens to odom from the drivers
        subscriber_ = this->create_subscription<nav_msgs::msg::Odometry>("/odom", 10, std::bind(&BurgerBot::odom_callback, this, std::placeholders::_1));
        subscriber_dtmf_ = this->create_subscription<std_msgs::msg::String>("/dtmf", 10, std::bind(&BurgerBot::dtmf_callback, this, std::placeholders::_1));

        // A new file name for each run, so old data isn't overwritten
        std::string filename = "odom_log_" + std::to_string(std::time(nullptr)) + ".csv";
        log_file_.open(filename);

        if (!log_file_.is_open())
        {
            RCLCPP_ERROR(this->get_logger(), "Could not open %s", filename.c_str());
        }
        else
        {
            log_file_ << "time,x,y,yaw,state\n" << std::fixed << std::setprecision(4);
            RCLCPP_INFO(this->get_logger(), "Logging to %s", filename.c_str());
        }
    }

private:
    std::shared_ptr<ScanReader> scan_reader_;
    double x_ = 0.0;
    double y_ = 0.0;
    double x_start_ = 0.0;
    double y_start_ = 0.0;
    double yaw_ = 0.0;
    bool have_odom_ = false;

    // Variables for state machine
    bool entered_ = false;
    enum State { IDLE, DRIVE, TURN, STOP, TIMER, OBSTACLE };
    State state_ = IDLE;
    double dist = 0.0;
    double yaw_target_ = 0.0; // the turn direction we wwant
    double turn_amount_ = -M_PI / 2;  // right now it is set to 90 degrees 
    double drive_target_ = 1.0;

    // Variables for the pause (TIMER state)
    rclcpp::Time timer_start_; // When the pause started
    double wait_duration_ = 0.0; // How long to pause, in seconds

    // Variables to integrate dtmf tones

    struct Command {
        int state_cmd;
        int amount_cmd;
    };
    std::deque<Command> command_queue_; // We use deque, because it has certain features vector doesn't such as pop_front which makes it easier to keep track of commands that have already been executed
    Command current_command_;
    bool listening_ = false; // Tjekker om robotten lytter
    std::string command_buffer_ = ""; // We use a buffer because we get ALL the commands at once
    bool run_ = false;
    double yaw_straight_ = 0.0;

    // Lidar variables
    std::deque<Command> detour_queue_; // Queue to store detour commands
    bool detour_ = false; // Flag to indicate if we are currently executing a detour
    double savedRoute_x = 0.0, savedRoute_y = 0.0, savedRoute_yaw = 0.0, savedRoute_target = 0.0;
    int detour_dir_ = 0;                 // 1 = left, -1 = right
    bool tried_other_side_ = false;
    bool f_ = false, l_ = false, r_ = false;
    double corner_x_ = 0.0, corner_y_ = 0.0;   // the corners of the obstacle, so we can calculate the distance to drive back to the line after detour

    // Variables for data transfer
    std::ofstream log_file_;
    double log_start_time_ = -1.0;


    double normalize_angle(double angle)
    {
        return std::atan2(std::sin(angle), std::cos(angle)); // Is needed because once the robot moves past 180 degrees, the angle will be negative, so we need to normalize it to be between -pi and pi
    }

    void odom_callback(const nav_msgs::msg::Odometry::ConstSharedPtr msg)
    {
        x_ = msg->pose.pose.position.x; // Get x-position as defined in the odometry message
        y_ = msg->pose.pose.position.y; // Get y-position as defined in the odometry message

        yaw_ = tf2::getYaw(msg->pose.pose.orientation);

        have_odom_ = true;

        if (log_file_.is_open())
        {
            double t = rclcpp::Time(msg->header.stamp).seconds();
            if (log_start_time_ < 0.0)
            {
                log_start_time_ = t; // first sample is time 0
            }

            log_file_ << t - log_start_time_ << ','
                << x_ << ','
                << y_ << ','
                << yaw_ << ','
                << static_cast<int>(state_) << '\n';
        }

    }

    void dtmf_callback(const std_msgs::msg::String::ConstSharedPtr msg)
    {
        if (msg->data.empty())
        {
            return; // If there is no data sent, we do nothing
        }

        for (char c : msg->data)
        {
            if (c == '*')
            {
                listening_ = true; // We are now listening for commands
                command_buffer_.clear(); // Reset the buffer
                RCLCPP_INFO(this->get_logger(), "Listening for commands.");
                continue;
            }



            else if (c == '#' && listening_)
            {
                listening_ = false; // We stop listening for commands because # is the last char
                RCLCPP_INFO(this->get_logger(), "Stopped listening for commands.");


                if (command_buffer_.empty())
                {
                    RCLCPP_WARN(this->get_logger(), "Empty command.");
                    continue;
                }
                int state_cmd = command_buffer_[0] - '0'; // Convert char to int and ensure the first number is always tee state
                int amount_cmd = 0;
                if (command_buffer_.size() > 1) // Check if there is an amount after the state command
                {
                    try
                    {
                        amount_cmd = std::stoi(command_buffer_.substr(1)); // Everything after the first char is going to be amount
                    }
                    catch (const std::exception&)
                    {
                        RCLCPP_WARN(this->get_logger(), "Invalid amount command.");
                        continue;
                    }
                }


                if (state_cmd == 0)
                {
                    state_ = IDLE; // We set the state to idle, so that we can stop the robot
                    entered_ = false;
                    run_ = false; // We set run_ to false, so that we stop executing commands
                    command_queue_.clear(); // Clear the command queue because we want to stop all commands
                    listening_ = false; // So we can go back to listening if we want to
                    detour_queue_.clear();
                    detour_ = false;


                }
                else if (state_cmd == 9)
                {
                    run_ = true; // We set run_ to true, so that we can start executing commands
                }


                else if (state_cmd == 1 || state_cmd == 2 || state_cmd == 3)
                {
                    if (state_cmd == 1) // Drive straight. There is no reverse for this right now
                    {
                        if (amount_cmd > 1000)
                        {
                            RCLCPP_WARN(this->get_logger(), "Drive command out of range. Must be between less than 1000.");
                        }
                        else
                        {
                            Command new_cmd;
                            new_cmd.state_cmd = state_cmd;
                            new_cmd.amount_cmd = amount_cmd;
                            command_queue_.push_back(new_cmd); // Add new cmd to queue
                            RCLCPP_INFO(this->get_logger(), "Command added to queue: state=%d, amount=%d", state_cmd, amount_cmd);
                        }

                    }
                    else if (state_cmd == 2) // Turn left
                    {
                        if (amount_cmd > 360 || amount_cmd < 0)
                        {
                            RCLCPP_WARN(this->get_logger(), "Turn command out of range. Must be between 0 and 360.");
                        }
                        else
                        {
                            Command new_cmd;
                            new_cmd.state_cmd = state_cmd;
                            new_cmd.amount_cmd = amount_cmd;
                            command_queue_.push_back(new_cmd); // Add new cmd to queue
                            RCLCPP_INFO(this->get_logger(), "Command added to queue: state=%d, amount=%d", state_cmd, new_cmd.amount_cmd);
                        }
                    }
                    else if (state_cmd == 3) // Turn right
                    {
                        if (amount_cmd > 360 || amount_cmd < 0)
                        {
                            RCLCPP_WARN(this->get_logger(), "Turn command out of range. Must be between 0 and 360.");
                        }
                        else
                        {
                            Command new_cmd;
                            new_cmd.state_cmd = state_cmd;
                            new_cmd.amount_cmd = amount_cmd;
                            command_queue_.push_back(new_cmd); // Add new cmd to queue
                            RCLCPP_INFO(this->get_logger(), "Command added to queue: state=%d, amount=%d", state_cmd, new_cmd.amount_cmd);
                        }
                    }


                }
                else if (state_cmd == 4) // Pause. amount is in seconds
                {
                    Command new_cmd;
                    new_cmd.state_cmd = state_cmd;
                    new_cmd.amount_cmd = amount_cmd;
                    command_queue_.push_back(new_cmd); // Add new cmd to queue
                    RCLCPP_INFO(this->get_logger(), "Command added to queue: state=%d, amount=%d", state_cmd, amount_cmd);
                }
                else
                {
                    RCLCPP_WARN(this->get_logger(), "Invalid command. State must be 0, 1, 2, 3 or 9.");
                }

                command_buffer_.clear(); // Clear the buffer after processing the command
            }
            else if (listening_)
            {
                if (c >= '0' && c <= '9') // So we don't get a random letter or symbol, we only want to accept digits
                {
                    command_buffer_ += c; // Add the char to the buffer
                }
                else
                {
                    RCLCPP_WARN(this->get_logger(), "Invalid character received while listening. Only digits are allowed.");
                }
            }
        }

    }




    void control_loop()
    {

        // how the robot drives
        geometry_msgs::msg::TwistStamped cmd;


        std::string obstacle = scan_reader_->obstacle();
        f_ = obstacle.find('F') != std::string::npos;
        l_ = obstacle.find('L') != std::string::npos;
        r_ = obstacle.find('R') != std::string::npos;


        if (f_ && (state_ == DRIVE || state_ == OBSTACLE))
        {
            if (!detour_) // object on the route 
            {
                if (!r_) // right is clear, so we detour right
                {
                    detour_dir_ = -1; //minus one means right, plus one means left
                    tried_other_side_ = false;
                    detour_queue_ = { { 3,90 },{ 5,0 },{ 2,90 },{ 5,0 },{ 2,90 },{ 8,0 },{ 3,90 },{ 7,0 } }; //right, continue while blocked, left, continue while blocked, left, back to the line, right, continue on route
                }
                else if (!l_)
                {
                    detour_dir_ = 1;
                    tried_other_side_ = false;
                    detour_queue_ = { { 2,90 },{ 6,0 },{ 3,90 },{ 6,0 },{ 3,90 },{ 8,0 },{ 2,90 },{ 7,0 } }; //left, continue while blocked, right, continue while blocked, right, back to the line, left, continue on route
                }
                if (!detour_queue_.empty()) // we process the the commands in idle
                {
                    state_ = IDLE;
                    entered_ = false;
                }
            }
            else  // object on a detour
            {
                if (state_ == OBSTACLE)
                {
                    double out_yaw = savedRoute_yaw + detour_dir_ * M_PI / 2;
                    bool going_out = std::fabs(normalize_angle(yaw_ - out_yaw)) < 0.3;


                    if (going_out) // we haven't reached the corner yet, so we can go straight back to the line with cmd 8 and continue from there
                    {
                        if (detour_dir_ == -1) // tried right, now left
                        {
                            detour_dir_ = 1;
                            detour_queue_ = { { 2,180 },{ 8,0 },{ 6,0 },{ 3,90 },{ 6,0 },{ 3,90 },{ 8,0 },{ 2,90 },{ 7,0 } };
                        }
                        else // tried left, now right
                        {
                            detour_dir_ = -1;
                            detour_queue_ = { { 2,180 },{ 8,0 },{ 5,0 },{ 2,90 },{ 5,0 },{ 2,90 },{ 8,0 },{ 3,90 },{ 7,0 } };
                        }
                    }
                    else  // we have passed one 
                    {
                        int back = std::hypot(x_ - corner_x_, y_ - corner_y_) * 100.0; // Calculate the distance to drive back to the corner in cm

                        if (detour_dir_ == -1) // tried right, now left
                        {
                            detour_dir_ = 1;
                            detour_queue_ = { { 2,180 },{ 1,back },{ 3,90 },{ 8,0 },{ 5,0 },{ 3,90 },{ 5,0 },{ 3,90 },{ 8,0 },{ 2,90 },{ 7,0 } };
                        }
                        else // tried left, now right
                        {
                            detour_dir_ = -1;
                            detour_queue_ = { { 2,180 },{ 1,back },{ 2,90 },{ 8,0 },{ 6,0 },{ 2,90 },{ 6,0 },{ 2,90 },{ 8,0 },{ 3,90 },{ 7,0 } };
                        }
                    }

                    state_ = IDLE;
                    entered_ = false;
                }
            }

            cmd.header.stamp = this->now();
            publisher_->publish(cmd);
            return;
        }

        switch (state_)
        {
        case IDLE:
        {
            bool have_command_ = false; // Reset the have_command_ flag at the beginning of the IDLE state

            if (have_odom_ == true && run_ == true) // Check if we have odom readings
            {


                if (!detour_queue_.empty())
                {
                    current_command_ = detour_queue_.front(); // Get the first command in the detour queue
                    detour_queue_.pop_front(); // Remove the command from the detour queue
                    detour_ = true; // Set the detour flag to true
                    have_command_ = true; // We have a command to execute
                }

                else if (!command_queue_.empty())
                {
                    current_command_ = command_queue_.front(); // Get the first command in the queue
                    command_queue_.pop_front(); // Remove the command from the queue
                    detour_ = false; // Set the detour flag to false
                    have_command_ = true; // We have a command to execute
                }

                if (have_command_)
                {
                    if (current_command_.state_cmd == 1) // Drive straight
                    {
                        drive_target_ = current_command_.amount_cmd / 100.0; // Convert cm to meters
                        if (detour_ == false)
                        {
                            savedRoute_x = x_; // Save the current x position before starting the detour
                            savedRoute_y = y_; // Save the current y position before starting the detour
                            savedRoute_yaw = yaw_; // Save the current yaw before starting the detour
                            savedRoute_target = drive_target_; // Save the current drive target before starting the detour
                        }
                        state_ = DRIVE;
                    }
                    else if (current_command_.state_cmd == 2 || current_command_.state_cmd == 3) // Turn left or right
                    {
                        turn_amount_ = current_command_.amount_cmd * M_PI / 180.0; // Convert degrees to radians
                        if (current_command_.state_cmd == 3)
                        {
                            turn_amount_ = -turn_amount_;
                        }
                        state_ = TURN;
                    }
                    else if (current_command_.state_cmd == 4)
                    {
                        wait_duration_ = current_command_.amount_cmd; // Pause for the specified amount of time (seconds)
                        state_ = TIMER;
                    }
                    else if (current_command_.state_cmd == 5 || current_command_.state_cmd == 6) // Detour left or right
                    {

                        state_ = OBSTACLE; // Set the state to OBSTACLE to handle the detour

                    }
                    else if (current_command_.state_cmd == 7)
                    {
                        double driven_distance = std::hypot(x_ - savedRoute_x, y_ - savedRoute_y); // Calculate the distance driven during the detour
                        double remaining_distance = std::fabs(savedRoute_target) - driven_distance; // Calculate the remaining distance to drive after the detour

                        detour_ = false; // Reset the detour flag
                        if (remaining_distance > 0.0)
                        {
                            drive_target_ = remaining_distance; // Set the drive target to the remaining distance
                            state_ = DRIVE; // Set the state to DRIVE to continue driving after the detour
                        }
                        else
                        {
                            RCLCPP_INFO(this->get_logger(), "Detour completed. No remaining distance to drive.");
                            state_ = IDLE; // No remaining distance, go back to IDLE
                        }
                    }
                    else if (current_command_.state_cmd == 8)    // drive back to the route line
                    {
                        drive_target_ = std::fabs(-(x_ - savedRoute_x) * std::sin(savedRoute_yaw) // We need to calculate the extra distance from driving the wrong way
                            + (y_ - savedRoute_y) * std::cos(savedRoute_yaw));
                        state_ = DRIVE;
                    }
                    entered_ = false; // Reset entered_ for the new state
                }
                else if (command_queue_.empty() && detour_queue_.empty())
                {
                    run_ = false; // We set run_ to false, so that we stop executing commands
                    RCLCPP_INFO_THROTTLE(this->get_logger(), *this->get_clock(), 1000, "Command queue is empty. Waiting for commands.");
                }
            }
            break;
        }

        case DRIVE:
        {
            if (!entered_)
            {
                x_start_ = x_; // Reset the x_ position
                y_start_ = y_; // reset the y_ position
                entered_ = true; // Set entered true, so that we don't reset the x_start_ and y_start_ positions again
                yaw_straight_ = yaw_; // Store the current yaw as the straight direction
            }


            dist = std::hypot(x_ - x_start_, y_ - y_start_); // Calculate the distance travelled in the plane (so straight ahead)
            double remaining = std::fabs(drive_target_) - dist;
            double k = 1.0; // Proportionality constant
            double straight_error = normalize_angle(yaw_straight_ - yaw_);
            double correction = k * straight_error;


            if (dist >= std::fabs(drive_target_))
            {
                state_ = IDLE;
                entered_ = false; // we leave drive State, so we mark it false, to reset it
            }
            else
            {
                if (drive_target_ > 0)
                {
                    if (remaining <= 0.05)
                    {
                        cmd.twist.linear.x = 0.03; // Slow down before stopping
                        cmd.twist.angular.z = correction;
                    }
                    else
                    {
                        cmd.twist.linear.x = 0.1; //the speed we drive with. So this just says drive forward
                        cmd.twist.angular.z = correction;
                    }
                }
                else
                {
                    if (remaining <= 0.05)
                    {
                        cmd.twist.linear.x = -0.02; // Slow down before stopping
                        cmd.twist.angular.z = -correction;
                    }
                    else
                    {
                        cmd.twist.linear.x = -0.05; // drive backwards
                        cmd.twist.angular.z = -correction;
                    }
                }
            }

            break;
        }

        case TURN:
        {
            if (!entered_)
            {
                yaw_target_ = normalize_angle(yaw_ + turn_amount_); // Our yaw target (turn target) is the normalized angle of the acutal yaw, plus the turn amount we want
                entered_ = true;
            }
            double error = normalize_angle(yaw_target_ - yaw_); // We need to calculate the error between the yaw target and the actual yaw to know when to stop turning
            if (std::fabs(error) < 0.02) // We take the abs value of the error, cause it can be negative. When we are less than 0.03 radians from the target, we stop turning. If value is positive, it is left, if negative, right
            {
                state_ = IDLE;
                entered_ = false;
            }
            else
            {
                if (error > 0) // yaw target is left
                {
                    if (error > 0 && std::fabs(error) < 0.3)
                    {
                        cmd.twist.angular.z = 0.1; // slow down before turning
                    }
                    else
                    {
                        cmd.twist.angular.z = 0.3; // turn left
                    }

                }
                else // yaw target is right
                {
                    if (error < 0 && std::fabs(error) < 0.3)
                    {
                        cmd.twist.angular.z = -0.1; // slow down before turning
                    }
                    else
                    {
                        cmd.twist.angular.z = -0.3; // turn right
                    }
                }
            }
            break;
        }
        case STOP:
        {
            cmd.twist.linear.x = 0.0;
            cmd.twist.angular.z = 0.0;
            break;
        }
        case TIMER: // Pause without blocking the node
        {
            if (!entered_)
            {
                timer_start_ = this->now(); // Remember when the pause started
                entered_ = true;
            }
            // cmd is all zeros, so the robot stands still while we wait
            if ((this->now() - timer_start_).seconds() >= wait_duration_)
            {
                state_ = IDLE;
                entered_ = false;
            }
            break;
        }
        case OBSTACLE:
        {
            bool blocked = false;
            if (current_command_.state_cmd == 5)
            {
                blocked = l_; // If we are detouring left, check if left is blocked
            }
            else if (current_command_.state_cmd == 6)
            {
                blocked = r_; // If we are detouring right, check if right is blocked
            }


            if (blocked) // If we are completely blocked in we reset
            {
                cmd.twist.linear.x = 0.1;

            }
            else
            {
                corner_x_ = x_; // remember where the corner was
                corner_y_ = y_;
                state_ = IDLE; // If we are not blocked, we go back to IDLE to continue executing commands
                entered_ = false;
            }

            break;
        }

        }


        cmd.header.stamp = this->now();
        publisher_->publish(cmd);

        RCLCPP_INFO_THROTTLE(this->get_logger(), *this->get_clock(), 1000, "x=%.2f y=%.2f yaw=%.2f", x_, y_, yaw_);

    }

    rclcpp::Publisher<geometry_msgs::msg::TwistStamped>::SharedPtr publisher_;
    rclcpp::TimerBase::SharedPtr timer_;
    rclcpp::Subscription<nav_msgs::msg::Odometry>::SharedPtr subscriber_;
    rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscriber_dtmf_;

};

int main(int argc, char* argv[])
{
    rclcpp::init(argc, argv);
    auto scan_reader = std::make_shared<ScanReader>(false); // set to no log output, remove false to see output
    auto burger_bot = std::make_shared<BurgerBot>(scan_reader);


    rclcpp::executors::SingleThreadedExecutor executor;
    executor.add_node(scan_reader);
    executor.add_node(burger_bot);
    executor.spin();

    rclcpp::shutdown();
    return 0;
}
