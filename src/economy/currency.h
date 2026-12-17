#pragma once

class Ledger{
    public:
    int currency();
    int score();
    void earn(int amount);
    bool spend(int amount);
    private:
    int currency_ = 0;
    int score_ =0;
};