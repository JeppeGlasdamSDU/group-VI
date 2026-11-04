#include <chrono>
#include <memory>
#include <string>
#include <cmath>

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

    }

private:
    double x_ = 0.0;
    double y_ = 0.0;
    double x_start_ = 0.0;
    double y_start_ = 0.0;
    double yaw_ = 0.0;
    bool have_odom_ = false;
    bool entered_ = false;
    enum State {IDLE, DRIVE, TURN, STOP};
    State state_ = IDLE;
    double dist = 0.0;
    double yaw_target_ = 0.0; // the turn direction we wwant
    double turn_amount_ = M_PI / 2;  // right now it is set to 90 degrees counter clock wise (as that is positive)



    double normalize_angle(double angle)
    {
        return std::atan2(std::sin(angle), std::cos(angle));
    }

    void odom_callback(const nav_msgs::msg::Odometry::ConstSharedPtr msg)
    {
        x_ = msg->pose.pose.position.x;
        y_ = msg->pose.pose.position.y;

        yaw_ = tf2::getYaw(msg->pose.pose.orientation);

        have_odom_ = true;

    }
    

    void control_loop()
    {

        // how the robot drives
        geometry_msgs::msg::TwistStamped cmd;

        switch(state_)
        {
            case IDLE:
            {
                if (have_odom_ == true) // Check if we have odom readings
                {
                    state_ = DRIVE; // if we do, set to drive state
                    entered_ = false; // Make sure we reset the entered_ variable so that we can enter the DRIVE state properly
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
                }
                dist = std::hypot(x_ - x_start_, y_ - y_start_); // Calculate the distance travelled in the plane (so straight ahead)
                if (dist >= 0.5)
                {
                    state_ = TURN;
                    entered_ = false; // we leave drive State, so we mark it false, to reset it
                }
                else
                {
                    cmd.twist.linear.x = 0.05; //the speed we drive with. So this just says drive forward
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
                if (std::fabs(error) < 0.03) // We take the abs value of the error, cause it can be negative. When we are less than 0.03 radians from the target, we stop turning. If value is positive, it is left, if negative, right
                    {
                    state_ = STOP;
                    entered_ = false;
                    }
                else
                    if (error > 0) // yaw target er mod venstre
                    {
                        cmd.twist.angular.z = 0.3;    // drej mod venstre
                    }
                    else // yaw target er mod højre
                    {
                        cmd.twist.angular.z = -0.3;   // drej mod højre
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

};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<BurgerBot>());
  rclcpp::shutdown();
  return 0;
}
