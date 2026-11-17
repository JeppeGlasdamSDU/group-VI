#include <chrono>
#include <memory>
#include <string>
#include <cmath>
#include <sstream>
#include <deque>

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

    BurgerBot() : Node("burger_bot")
    {
        // publisher to drive straight
        publisher_ = this->create_publisher<geometry_msgs::msg::TwistStamped>("/cmd_vel", 10);

        // timer: Calls control_loop 10 times a second 
        timer_ = this->create_wall_timer(100ms,std::bind(&BurgerBot::control_loop, this));

        // subsriber that listens to odom from the drivers
        subscriber_ = this->create_subscription<nav_msgs::msg::Odometry>("/odom", 10, std::bind(&BurgerBot::odom_callback, this, std::placeholders::_1));
        subscriber_dtmf_ = this->create_subscription<std_msgs::msg::String>("/dtmf", 10, std::bind(&BurgerBot::dtmf_callback, this, std::placeholders::_1));
    }

private:
    double x_ = 0.0;
    double y_ = 0.0;
    double x_start_ = 0.0;
    double y_start_ = 0.0;
    double yaw_ = 0.0;
    bool have_odom_ = false;

    // Variables for state machine
    bool entered_ = false;
    enum State {IDLE, DRIVE, TURN, STOP};
    State state_ = IDLE;
    double dist = 0.0;
    double yaw_target_ = 0.0; // the turn direction we wwant
    double turn_amount_ = -M_PI / 2;  // right now it is set to 90 degrees 
    double drive_target_ = 1.0;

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
                            new_cmd.amount_cmd = -amount_cmd;
                            command_queue_.push_back(new_cmd); // Add new cmd to queue
                            RCLCPP_INFO(this->get_logger(), "Command added to queue: state=%d, amount=%d", state_cmd, new_cmd.amount_cmd);
                        }
                    }
                    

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

        switch(state_)
        {
            case IDLE:
            {
                if (have_odom_ == true && run_ == true && !command_queue_.empty()) // Check if we have odom readings
                {
                    current_command_ = command_queue_.front(); // Get the first command in the queue
                    command_queue_.pop_front(); // Remove the command from the queue

                    if (current_command_.state_cmd == 1) // Drive straight
                    {
                        drive_target_ = current_command_.amount_cmd / 100.0; // Convert cm to meters
                        state_ = DRIVE;
                    }
                    else if (current_command_.state_cmd == 2 || current_command_.state_cmd == 3) // Turn left or right
                    {
                        turn_amount_ = current_command_.amount_cmd * M_PI / 180.0; // Convert degrees to radians
                        state_ = TURN;
                    }
                    entered_ = false; // Reset entered_ for the new state
                }
                else if (command_queue_.empty())
                {
                    run_ = false; // We set run_ to false, so that we stop executing commands
                    RCLCPP_INFO_THROTTLE(this->get_logger(), *this->get_clock(), 1000, "Command queue is empty. Waiting for commands.");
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
                            cmd.twist.linear.x = 0.02; // Slow down before stopping
                            cmd.twist.angular.z = correction;
                        }
                        else 
                        {
                            cmd.twist.linear.x = 0.05; //the speed we drive with. So this just says drive forward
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

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<BurgerBot>());
  rclcpp::shutdown();
  return 0;
}