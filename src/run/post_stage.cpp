#include "run/post_stage.h"

#include <stdexcept>

PostStageFlow::PostStageFlow(bool is_final, bool practice)
    : is_final_(is_final), practice_(practice) {}

PostStageStep PostStageFlow::current() const {
    return step_;
}

void PostStageFlow::advance() {
    switch (step_) {
    case PostStageStep::Results:
        if (is_final_)        step_ = PostStageStep::Ending;
        else if (practice_)   step_ = PostStageStep::StageSelect;   // practice skips the shop
        else                  step_ = PostStageStep::Shop;
        return;

    case PostStageStep::Shop:
        step_ = PostStageStep::StageSelect;
        return;

    case PostStageStep::Ending:
        // A real final stage ends the run. Practice returns to stage select.
        step_ = practice_ ? PostStageStep::StageSelect : PostStageStep::Done;
        return;

    case PostStageStep::StageSelect:
        step_ = PostStageStep::Done;
        return;

    case PostStageStep::Done:
        throw std::logic_error("PostStageFlow::advance: the flow has already finished");
    }
}
