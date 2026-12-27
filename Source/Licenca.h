#pragma once
#include <juce_core/juce_core.h>

namespace licenca
{
// Confere apenas o formato; nao comprova que o e-mail existe.
inline bool emailValido (const juce::String& e)
{
    const int arroba = e.indexOfChar ('@');
    return arroba > 0 && arroba == e.lastIndexOfChar ('@') && ! e.containsAnyOf (" \t\r\n,;")
        && e.lastIndexOfChar ('.') > arroba + 1 && ! e.endsWithChar ('.');
}
inline juce::File arquivo()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("DAVI EQ/ativacao.xml");
}
inline bool jaAtivado()
{
    auto xml = juce::parseXML (arquivo());
    return xml != nullptr && emailValido (xml->getStringAttribute ("email"));
}
inline juce::String ativar (const juce::String& digitado)
{
    const auto email = digitado.trim().toLowerCase();
    if (! emailValido (email)) return "Digite um e-mail valido.";
    juce::XmlElement xml ("ativacao");
    xml.setAttribute ("email", email);
    arquivo().getParentDirectory().createDirectory();
    return xml.writeTo (arquivo()) ? juce::String() : juce::String ("Nao foi possivel salvar a ativacao.");
}
}
