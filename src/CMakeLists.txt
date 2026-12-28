add_library(retronomicon-conversation
    ${RETRO_CONVERSATION_DIR}/src/conversation/character.cpp
    ${RETRO_CONVERSATION_DIR}/src/conversation/character_loader.cpp
    ${RETRO_CONVERSATION_DIR}/src/conversation/conversation_document.cpp
    ${RETRO_CONVERSATION_DIR}/src/conversation/dialogue_scene.cpp
    ${RETRO_CONVERSATION_DIR}/src/conversation/conversation_loader.cpp
    ${RETRO_CONVERSATION_DIR}/src/conversation/conversation_node.cpp
    ${RETRO_CONVERSATION_DIR}/src/conversation/conversation_state.cpp
)

target_include_directories(retronomicon-conversation
    PUBLIC
        ${RETRO_CONVERSATION_DIR}/include
        ${RETRO_INCLUDE_DIR}
)

target_link_libraries(retronomicon-conversation
    PUBLIC
        retronomicon
        nlohmann_json::nlohmann_json
)

if(TARGET Catch2::Catch2WithMain)
    add_executable(retronomicon-conversation-tests
        ${RETRO_CONVERSATION_DIR}/tests/test_character_loader.cpp
        ${RETRO_CONVERSATION_DIR}/tests/test_conversation_loader.cpp
        ${RETRO_CONVERSATION_DIR}/tests/test_dialogue_scene.cpp
    )

    target_link_libraries(retronomicon-conversation-tests
        PRIVATE
            retronomicon-conversation
            Catch2::Catch2WithMain
    )

    retronomicon_register_tests(retronomicon-conversation-tests)
endif()
