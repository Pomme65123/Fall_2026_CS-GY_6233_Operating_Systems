#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <vector>

struct PageTableEntry
{
    int frame_number;
    bool present;
    bool reference;
};

std::vector<int> PageTraceGenerator(int n, int p)
{
    std::vector<int> trace(n);
    for (int i = 0; i < n; i++)
    {
        trace[i] = std::rand() % p;
    }
    return trace;
}

int FindVictim(std::vector<PageTableEntry> &page_table, int &clock_hand)
{
    int p = static_cast<int>(page_table.size());
    while (true)
    {
        if (page_table[clock_hand].present)
        {
            if (page_table[clock_hand].reference)
            {
                page_table[clock_hand].reference = false;
            }
            else
            {
                int victim = clock_hand;
                clock_hand = (clock_hand + 1) % p;
                return victim;
            }
        }
        clock_hand = (clock_hand + 1) % p;
    }
}

int Simulate(const std::vector<int> &trace, int p, int f)
{

    std::vector<int> frames_list(f);
    for (int i = 0; i < f; i++)
    {
        frames_list[i] = i;
    }

    int next_free_frame = 0;

    std::vector<PageTableEntry> page_table(p, {-1, false, false});

    int num_page_faults = 0;
    int clock_hand = 0;

    for (int page : trace)
    {
        if (page_table[page].present)
        {
            page_table[page].reference = true;
        }
        else
        {
            num_page_faults++;

            if (next_free_frame < f)
            {
                int frame = frames_list[next_free_frame++];
                page_table[page].frame_number = frame;
                page_table[page].present = true;
                page_table[page].reference = true;
            }
            else
            {
                int victim = FindVictim(page_table, clock_hand);
                int freed_frame = page_table[victim].frame_number;

                page_table[victim].present = false;
                page_table[victim].reference = false;
                page_table[victim].frame_number = -1;

                page_table[page].frame_number = freed_frame;
                page_table[page].present = true;
                page_table[page].reference = true;
            }
        }
    }

    return num_page_faults;
}

int main(int argc, char *argv[])
{
    if (argc != 3)
    {
        std::cerr << "arg error: " << argv[0] << " <n> <p>\n";
        return 1;
    }

    int n = std::atoi(argv[1]);
    int p = std::atoi(argv[2]);

    if (n < 16 || p < 8)
    {
        std::cerr << "Error: Requires n >= 16 and p >= 8.\n";
        return 1;
    }

    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    std::vector<int> trace = PageTraceGenerator(n, p);

    std::cout << "Page Trace (n=" << n << ", p=" << p << "):\n";
    for (int i = 0; i < n; i++)
    {
        std::cout << trace[i] << (i + 1 < n ? " " : "\n\n");
    }

    std::ofstream csv("results.csv");
    csv << "Frames,Page_Faults\n";

    std::cout << "Frames\tPage Faults\n";

    for (int i = 4; i <= p; i++)
    {
        int faults = Simulate(trace, p, i);
        std::cout << i << "\t" << faults << "\n";
        csv << i << "," << faults << "\n";
    }

    csv.close();

    return 0;
}