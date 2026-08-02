#include "Server.hpp"

int main(int ac, char **av)
{
    if (ac != 3)
    {
        std::cerr << "Error: " << av[0] << " <port> <password>" << std::endl;
        return 1;
    }
    try
    {
        Server server(av[1], av[2]);
        server.start();
    }
    catch(const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
    }
}