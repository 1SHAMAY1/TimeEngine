#pragma once
#include "PreRequisites.h"
#include "InputMappingContext.hpp"
#include "Input.hpp"
#include "KeyCodes.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

class TopDownIMC : public InputMappingContext
{
public:
    TopDownIMC() : InputMappingContext("IMC_TopDown")
    {
        SetupMappings();
    }

    virtual ~TopDownIMC() override = default;

    void SetupMappings()
    {
        // Action: MoveUp (W, Up)
        {
            ActionKeyMapping m1;
            m1.Action = InputAction("MoveUp", EInputActionValueType::Digital);
            m1.BindingType = EInputBindingType::Keyboard;
            m1.Code = TECast<uint32_t>(Key::W);
            m1.IsRemappable = true;
            AddMapping(m1);

            ActionKeyMapping m2 = m1;
            m2.Code = TECast<uint32_t>(Key::Up);
            AddMapping(m2);
        }

        // Action: MoveDown (S, Down)
        {
            ActionKeyMapping m1;
            m1.Action = InputAction("MoveDown", EInputActionValueType::Digital);
            m1.BindingType = EInputBindingType::Keyboard;
            m1.Code = TECast<uint32_t>(Key::S);
            m1.IsRemappable = true;
            AddMapping(m1);

            ActionKeyMapping m2 = m1;
            m2.Code = TECast<uint32_t>(Key::Down);
            AddMapping(m2);
        }

        // Action: MoveLeft (A, Left)
        {
            ActionKeyMapping m1;
            m1.Action = InputAction("MoveLeft", EInputActionValueType::Digital);
            m1.BindingType = EInputBindingType::Keyboard;
            m1.Code = TECast<uint32_t>(Key::A);
            m1.IsRemappable = true;
            AddMapping(m1);

            ActionKeyMapping m2 = m1;
            m2.Code = TECast<uint32_t>(Key::Left);
            AddMapping(m2);
        }

        // Action: MoveRight (D, Right)
        {
            ActionKeyMapping m1;
            m1.Action = InputAction("MoveRight", EInputActionValueType::Digital);
            m1.BindingType = EInputBindingType::Keyboard;
            m1.Code = TECast<uint32_t>(Key::D);
            m1.IsRemappable = true;
            AddMapping(m1);

            ActionKeyMapping m2 = m1;
            m2.Code = TECast<uint32_t>(Key::Right);
            AddMapping(m2);
        }

        // Action: Dash (Space)
        {
            ActionKeyMapping m;
            m.Action = InputAction("Dash", EInputActionValueType::Digital);
            m.BindingType = EInputBindingType::Keyboard;
            m.Code = TECast<uint32_t>(Key::Space);
            m.IsRemappable = true;
            AddMapping(m);
        }

        // Action: Escape to Quit
        {
            ActionKeyMapping quitMapping;
            quitMapping.Action = InputAction("Quit", EInputActionValueType::Digital);
            quitMapping.BindingType = EInputBindingType::Keyboard;
            quitMapping.Code = TECast<uint32_t>(Key::Escape);
            quitMapping.IsRemappable = true;
            AddMapping(quitMapping);
        }
    }

    static TERef<TopDownIMC> Create()
    {
        return CreateRef<TopDownIMC>();
    }
};

