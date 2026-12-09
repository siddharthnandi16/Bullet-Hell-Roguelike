#pragma once

enum class PostStageStep { Results, Shop, StageSelect, Done };

// Drives the screens between stages. Created when StageRunner returns Complete.
class PostStageFlow {
public:
    PostStageFlow();

    PostStageStep current() const;

    // Called when the current screen is done. Moves to the next step.
    // Done is reached after StageSelect, and the game loop starts the next stage.
    void advance();

private:
    PostStageStep step_;
};
