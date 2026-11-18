#pragma once

#include <stdio.h>
#include <math.h>
#include <vector>
#include <cstdint>

#include "Sine.h"
#include <string>
#include <iostream>
/*
Tal systax
* == start
# == slut
*/
class control
{
private:
    speek s;

public:
    control() {};
    ~control() {};

    std::vector<char> package(std::string commando, std::string data)
    {
        std::vector<char> dtmf;
        std::vector<uint8_t> cheaksum;
        int lengde = 0;


        dtmf.push_back('*');
        for (int i = 0; i < commando.size(); i++)
        {
            dtmf.push_back(commando[i]);
        }
        
        dtmf.push_back(data.size()+ '0'); 
        for (size_t i = 0; i < data.size(); i++)
        {
            dtmf.push_back(data[i]);
        }

        for (size_t i = 1; i < dtmf.size(); i++)
        {
            cheaksum.push_back(dtmf[i] - '0');
            lengde = lengde + 1;
        }

        
        dtmf.push_back(damm_check(cheaksum.data(), cheaksum.size()) + '0');
        dtmf.push_back('#');

        std::cout << std::string(dtmf.begin(), dtmf.end()) << std::endl;
        return dtmf;
    }

    // Beregn kontrolciffer (afsender)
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

    

    std::vector<char> Number(int number)
    {
        std::vector<char> dtmf;
        std::string teksttal = std::to_string(number);
        
        
        dtmf.push_back('*');

        for (size_t  i = 0; i < teksttal.size(); i++)
        {
            dtmf.push_back(teksttal[i]);
        }
        dtmf.push_back('#');
        return dtmf;
    }

    void Calibatre()
    {
        std::vector<char> D = {'D','D','D','D','D','D','D','D','D','D','C','C','C','C','C'};
        s.talk(D);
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
                message += std::to_string(dtmf[i][j]); // 145 -> "145" (ikke tegnet med kode 145)
            }
            message += '#';
        }
        std::cout << "Besked: " << message << std::endl;
        return message;
    }


};





