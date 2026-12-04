#pragma once

#include "Layer.h"

#include <memory>
#include <vector>

namespace JuicyEngine
{

class LayerStack
{
public:
    LayerStack();
    ~LayerStack();

    void PushLayer(std::unique_ptr<Layer> layer);
    void PushOverlay(std::unique_ptr<Layer> overlay);
    void PopLayer(Layer* layer);
    void PopOverlay(Layer* overlay);
    void Cleanup();

    std::vector<std::unique_ptr<Layer>>::iterator begin()
    {
        return m_Layers.begin();
    }
    std::vector<std::unique_ptr<Layer>>::iterator end()
    {
        return m_Layers.end();
    }

private:
    std::vector<std::unique_ptr<Layer>>::iterator layers_end()
    {
        return m_Layers.begin() + static_cast<std::ptrdiff_t>(m_LayerInsert);
    }

    std::vector<std::unique_ptr<Layer>> m_Layers;
    size_t m_LayerInsert = 0;
};

} // namespace JuicyEngine