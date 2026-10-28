#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"
#include "geometry_msgs/msg/twist_stamped.hpp"

using namespace std::chrono_literals;

class BurgerBot : public rclcpp::Node
{
public:

    BurgerBot() : Node("burger_bot")
    {
        // publisher to send cmd_vel to motors
        publisher_ = this->create_publisher<geometry_msgs::msg::TwistStamped>("/cmd_vel", 10);

        // timer: Calls control_loop 10 times a second 
        timer_ = this->create_wall_timer(100ms,std::bind(&BurgerBot::control_loop, this));

    }

private:
    int tick_count = 0;
    

    void control_loop()
    {
        tick_count++;
        // how the robot drives
        geometry_msgs::msg::TwistStamped cmd;

        if(tick_count <= 50)
        {
            cmd.twist.linear.x = 0.05;
            cmd.twist.angular.z = 0.0;

        }
        else if (tick_count <= 100)
        {
            cmd.twist.linear.x = -0.05;
            cmd.twist.angular.z = 0.0;  
        }
        else if (tick_count <= 150)
        {
            cmd.twist.linear.x = 0.0;
            cmd.twist.angular.z = 0.05; 
        }
        else if (tick_count <= 200)
        {
            cmd.twist.linear.x = 0.0;
            cmd.twist.angular.z = -0.05; 
        }
        else
        {
            cmd.twist.linear.x = 0.0;
            cmd.twist.angular.z = 0.0;
        }
        cmd.header.stamp = this->now();
        publisher_->publish(cmd);
        
    }

    rclcpp::Publisher<geometry_msgs::msg::TwistStamped>::SharedPtr publisher_;
    rclcpp::TimerBase::SharedPtr timer_;

};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<BurgerBot>());
  rclcpp::shutdown();
  return 0;
}
