#include "jepch.h"
#include "LayerStack.h"

#include <algorithm>

namespace JuicyEngine
{

LayerStack::LayerStack()
{
    m_LayerInsert = 0;
}

LayerStack::~LayerStack()
{
    Cleanup();
}

void LayerStack::PushLayer(std::unique_ptr<Layer> layer)
{
    layer->OnAttach();
    m_Layers.emplace(layers_end(), std::move(layer));
    m_LayerInsert++;
}

void LayerStack::PushOverlay(std::unique_ptr<Layer> overlay)
{
    overlay->OnAttach();
    m_Layers.emplace_back(std::move(overlay));
}

void LayerStack::PopLayer(Layer* layer)
{
    auto layersEnd = layers_end();
    auto it = std::find_if(m_Layers.begin(), layersEnd, [layer](const std::unique_ptr<Layer>& item) { return item.get() == layer; });
    if (it != layersEnd)
    {
        (*it)->OnDetach();
        m_Layers.erase(it);
        m_LayerInsert--;
    }
}

void LayerStack::PopOverlay(Layer* overlay)
{
    auto it = std::find_if(layers_end(), m_Layers.end(), [overlay](const std::unique_ptr<Layer>& item) { return item.get() == overlay; });
    if (it != m_Layers.end())
    {
        (*it)->OnDetach();
        m_Layers.erase(it);
    }
}

void LayerStack::Cleanup()
{
    for (auto it = m_Layers.rbegin(); it != m_Layers.rend(); ++it)
    {
        if (*it)
            (*it)->OnDetach();
    }
    m_Layers.clear();
    m_LayerInsert = 0;
}

} // namespace JuicyEngine