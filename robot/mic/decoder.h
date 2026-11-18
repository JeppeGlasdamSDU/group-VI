
#pragma once
#include <stdio.h>
#include <math.h>
#include <vector>
#include <cstdint>
#include <string>
#include <iostream>

class decoder
{
private:
    std::string ack = "01";
    std::string nack = "11";

public:
    decoder(/* args */)
    {

    };

    ~decoder()
    {

    };
  
    uint8_t damm_check(const uint8_t *digits, uint8_t len)
    {
        uint8_t interim = 0;
        const uint8_t damm[10][10] = {
        {0,3,1,7,5,9,8,6,4,2},
        {7,0,9,2,1,5,4,8,6,3},
        {4,2,0,6,8,7,1,3,5,9},
        {1,7,5,0,9,8,3,4,2,6},
        {6,1,2,3,0,4,5,9,7,8},
        {3,6,7,4,2,0,9,5,8,1},
        {5,8,6,9,7,2,0,1,3,4},
        {8,9,4,5,3,6,2,0,1,7},
        {9,4,3,8,6,1,7,2,0,5},
        {2,5,8,1,4,3,6,7,9,0}
        };

        for (uint8_t i = 0; i < len; i++)
            interim = damm[interim][digits[i]];
        return interim;
    }
    
    bool damm_valid(const uint8_t *digits, uint8_t len) 
    {
        return damm_check(digits, len) == 0;
    }


    // Laver '0'-'9' om til 0-9. Andre tegn som '*' og '#' springes over
    std::vector<int> chartoint(std::vector<char> tegn)
    {
        std::vector<int> tal;
        for (size_t i = 0; i < tegn.size(); i++)
        {
            if (tegn[i] >= '0' && tegn[i] <= '9')
            {
                tal.push_back(tegn[i] - '0');
            }
        }
        return tal;
    }

       bool valid(std::vector<char> tegn)
    {
        std::vector<int> tal = chartoint(tegn);
        std::vector<uint8_t> cifre(tal.begin(), tal.end());
        return damm_valid(cifre.data(), cifre.size());
    }


    std::vector<int> decod(std::vector<char> tegn)
    {
        std::string commando = "";
        std::string data = "";
        std::vector<int> code;
        // Format: * + kommando (1 ciffer) + længde (1 ciffer) + data + kontrolciffer + #
        commando.push_back(tegn[1]);
        int lengde = tegn[2] - '0';

        for (int i = 3; i < 3 + lengde; i++)
        {
            data.push_back(tegn[i]);
        }
        
        code.push_back(std::stoi(commando));
        code.push_back(std::stoi(data));
        
        return code;
    }


    std::string makemessagetostring(std::vector<std::vector<int>> dtmf)
    {
        // Hver vector bliver til én besked: * + tallene som tegn + #
        // fx {{10, 145}, {3}} -> "*10145#*3#"
        std::string message = "";
        for (size_t i = 0; i < dtmf.size(); i++)
        {
            message += '*';
            for (size_t j = 0; j < dtmf[i].size(); j++)
            {
                message += std::to_string(dtmf[i][j]); 
            }
            message += '#';
        }
        std::cout << "Besked: " << message << std::endl;
        return message;
    }
    

};


