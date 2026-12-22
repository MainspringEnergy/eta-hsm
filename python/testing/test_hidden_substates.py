"""Transitions into hidden substates must not hide other transitions."""

import pytest

from ..parser import State, StateMachine, Transition


@pytest.mark.parametrize("options", [{"max_depth": 1}, {"do_not_expand": ["On"]}])
@pytest.mark.parametrize("order", [["Warming", "Fault", "Off"], ["Fault", "Off", "Warming"]])
def test_transitions_of_state_with_hidden_substates(tmp_path, options, order):
    """The order in which the transitions are declared does not matter."""
    machine = StateMachine("Heater", path=str(tmp_path))
    for name, parent in [("Top", None), ("Off", "Top"), ("Fault", "Top"), ("On", "Top"), ("Warming", "On")]:
        machine.add_state(State(name, parent=machine.state(parent) if parent else None))
    for target in order:
        machine.state("On").add_transition(
            Transition(source="On", events=["eTo" + target], target=target, guard="")
        )

    diagram = tmp_path / "diagram.txt"
    machine.generate_plant_uml(filename=str(diagram), **options)

    text = diagram.read_text()
    assert "On --> Fault : eToFault" in text
    assert "On --> Off : eToOff" in text
    assert "eToWarming" not in text
