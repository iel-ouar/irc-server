#include "Command.hpp"

std::string toUpper(const std::string &str)
{
    std::string result = str;

    for (size_t i = 0; i < result.length(); i++)
    {
        result[i] = std::toupper(result[i]);
    }
    return result;
}

Command parseCommand(const std::string &line)
{
    Command command;
    size_t i = 0;

    while (i < line.length() && std::isspace(line[i]))
        i++;
    
    while (i < line.length() && !std::isspace(line[i]))
    {
        command.cmd += line[i];
        i++;
    }
    command.cmd = toUpper(command.cmd);
    
    while (i < line.length())
    {
        while (i < line.length() && std::isspace(line[i]))
            i++;
        if (i < line.length())
            break;
        
        if (line[i] == ':')
        {
            command.params.push_back(line.substr(i + 1));
            break;
        }
        else
        {
            // Extract the parameter until the next space
            size_t start = i;
            while (i < line.length() && !std::isspace(line[i]))
                i++;
            command.params.push_back(line.substr(start, i - start));
        }
    }
    return command;
    
}