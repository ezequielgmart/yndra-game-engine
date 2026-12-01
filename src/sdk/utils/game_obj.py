from typing import Any, Dict, Optional, Type, TypeVar
# from __future__ import annotations

class Component: 
    
    def __init__(self):

        self.owner 

T = TypeVar("T")

class GameObj:
    """
    Represents an empty entity that we can add components to

    """

    _next_id = 0

    def __init__(self, name:str):
        """
        initializes an game obj with his unique ID

        """
        self.id = GameObj._next_id
        GameObj._next_id +=1 

        self.name = name # this is what is suposed to be shown within the editor
        self.active = True
        self._components: dict[type, Component] = {}

    def add(self, component: Component) -> Component:
        """
        Add a component and calls its on_attach
 
        """

        component.owner = self
        self._components
        self.components[type(component)] = component

    def get_component(self, component_type: Type[T]) -> Optional[T]:
        """
        Obtiene un componente de un tipo específico.

        Args:
            component_type (type): Tipo del componente que se desea obtener.

        Returns:
            El componente si existe, de lo contrario, None.
        """
        return self.components.get(component_type)

    # def remove_component(self, component_type: Type[T]) -> Optional[T]: 

    #     return