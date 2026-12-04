#pragma once
#include "Core/Wallet.h"
#include "Render/Button.h"
#include "Render/UI.h"
#include "Scene/Scene.h"

class EndingScene : public Scene {
public:
    EndingScene(int day, std::int64_t sales, std::int64_t quota, Wallet wallet);
    void Enter() override;
    void Exit() override;
    void Update(float deltaTime) override;
    void Render() override;

private:
    bool CanAdvance() const;
    void Layout(int width, int height);

    int day;
    std::int64_t sales;
    std::int64_t quota;
    Wallet wallet;
    bool passed;
    UI ui;
    Button resultButton;
    glm::vec4 panel{};
    float scale = 1.0f;
};
