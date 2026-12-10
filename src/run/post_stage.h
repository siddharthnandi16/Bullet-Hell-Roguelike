#pragma once

enum class PostStageStep { Results, Shop, StageSelect, Ending, Done };

// Drives the screens after a stage ends. Created when StageRunner returns Complete.
//   Real run, non-final: Results, Shop, StageSelect, Done
//   Real run, final:     Results, Ending, Done
//   Practice, either:    Results, [Ending if final], StageSelect, Done. No shop.
class PostStageFlow {
public:
    PostStageFlow(bool is_final, bool practice);

    PostStageStep current() const;

    // Moves to the next step. Throws std::logic_error if the flow is already Done.
    void advance();

private:
    bool is_final_;
    bool practice_;
    PostStageStep step_ = PostStageStep::Results;
};
