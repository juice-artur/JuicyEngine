#pragma once

extern JuicyEngine::Application* JuicyEngine::CreateApplication();

int main(int argc, char** argv)
{
    (void)(argc);
    (void)(argv);
    JuicyEngine::Log::Init();

    auto app = JuicyEngine::CreateApplication();
    app->Run();
    delete app;
}