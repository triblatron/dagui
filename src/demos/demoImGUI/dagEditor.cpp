#include "config/config.h"
#include "core/Node.h"
#include "core/Graph.h"
#include "MemoryNodeLibrary.h"
#include "core/SignalPath.h"
#include "NodeEditorLive.h"
#include "io/StreamFactory.h"
#include "io/OutputStream.h"
#include "core/TransactionLog.h"
#include "core/CommandSystem.h"
#include "io/BackingStore.h"
#include "NodeEditorCommand.h"
#include "node_editor.h"

#include <imnodes.h>
#include <imgui.h>
#include <ImGuiFileDialog.h>

#include <chrono>
#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>


namespace example
{
namespace
{
template<class T>
T clamp(T x, T a, T b)
{
    return std::min(b, std::max(x, a));
}

static float current_time_seconds = 0.f;
static bool  emulate_three_button_mouse = false;

ImU32 evaluate(const dagbase::Graph& graph, const int root_node)
{
    return 0;
}

namespace propertyeditor
{
    class NodePropertyInspector
    {
    public:
        NodePropertyInspector()
        {
        }

        ~NodePropertyInspector()
        {
            // Do nothing.
        }

        void editNode(dagbase::Node* node)
        {
            _node = node;
        }

        void show()
        {
            bool open = true;
            // Main body of the Demo window starts here.
            //if (!ImGui::Begin("Node Property Editor Demo", &open, 0))
            //{
            //    // Early out if the window is collapsed, as an optimization.
            //    ImGui::End();
            //    return;
            //}

            if (_node)
            {
                _node->edit(ImGui::GetCurrentContext());
            }
            //ImGui::End();
        }
    private:
        dagbase::Node* _node{ nullptr };
    };
}

class DagNodeEditor
{
private:
    std::ofstream* _recordStr{nullptr};
    dagbase::TransactionLog* _log{nullptr};
public:

    DagNodeEditor()
        : root_node_id_(-1),
          minimap_location_(ImNodesMiniMapLocation_BottomRight)
    {
        _recordStr = new std::ofstream("scratch/demoImGUI_log.lua");
        _log = new dagbase::TransactionLog();
        _log->setStr(_recordStr);
        _cmdSys.setLog(_log);
        _cmdSys.registerDispatch(dag::NodeEditorCommand::COMMAND_NOP, dag::NodeEditorCommand::COMMAND_ATTACH_SCRIPT+1, &dag::NodeEditorCommand::dispatch);
        registerCommand(dag::NodeEditorCommand::COMMAND_NOP);
        registerCommand(dag::NodeEditorCommand::COMMAND_CREATE_NODE);
        registerCommand(dag::NodeEditorCommand::COMMAND_CONNECT);
        registerCommand(dag::NodeEditorCommand::COMMAND_DISCONNECT);
        registerCommand(dag::NodeEditorCommand::COMMAND_SELECT);
        registerCommand(dag::NodeEditorCommand::COMMAND_CREATE_CHILD);
        registerCommand(dag::NodeEditorCommand::COMMAND_SET_ACTIVE_GRAPH);
        registerCommand(dag::NodeEditorCommand::COMMAND_DELETE_NODE);
        registerCommand(dag::NodeEditorCommand::COMMAND_COPY_NODE);
        registerCommand(dag::NodeEditorCommand::COMMAND_COMPARE_NODES);
        registerCommand(dag::NodeEditorCommand::COMMAND_CREATE_TEMPLATE);
        registerCommand(dag::NodeEditorCommand::COMMAND_BROWSE_DOWN);
        registerCommand(dag::NodeEditorCommand::COMMAND_BROWSE_UP);
        registerCommand(dag::NodeEditorCommand::COMMAND_SET_POSITION);
        registerCommand(dag::NodeEditorCommand::COMMAND_SERIALISE);
        registerCommand(dag::NodeEditorCommand::COMMAND_DESERIALISE);
        registerCommand(dag::NodeEditorCommand::COMMAND_TOPO_SORT);
        registerCommand(dag::NodeEditorCommand::COMMAND_ADD_PORT);
        registerCommand(dag::NodeEditorCommand::COMMAND_DELETE_PORT);
        registerCommand(dag::NodeEditorCommand::COMMAND_SET_PORT_VALUE);
        registerCommand(dag::NodeEditorCommand::COMMAND_SET_NODE_ACTIVE);
        registerCommand(dag::NodeEditorCommand::COMMAND_EVALUATE_GRAPH);
        registerCommand(dag::NodeEditorCommand::COMMAND_LOAD_SCRIPTS);
        registerCommand(dag::NodeEditorCommand::COMMAND_ATTACH_SCRIPT);
    }

    void registerCommand(dag::NodeEditorCommand::Command cmd)
    {
        auto command = new dag::NodeEditorCommand(nullptr);
        command->setNodeEditor(&nodeEditor_);
        command->cmd = cmd;
        auto actualStatus = _cmdSys.registerCommand(cmd, command);
    }

    void loadFonts()
    {
        auto io = ImGui::GetIO();
        _regularFont = io.Fonts->AddFontFromFileTTF("data/liberation-fonts-ttf-2.1.5/LiberationSans-Regular.ttf");
        _boldFont = io.Fonts->AddFontFromFileTTF("data/liberation-fonts-ttf-2.1.5/LiberationMono-Bold.ttf");
    }

    void restoreNodePositions()
    {
        nodeEditor_.eachNode([](dagbase::Node * node) {
            ImVec2 pos;
            pos.x = node->position()[0];
            pos.y = node->position()[1];
            ImNodes::SetNodeScreenSpacePos(node->id(), pos);
            return true;
        });

    }

    void saveFile()
    {
        if (_filename.empty())
        {
            IGFD::FileDialogConfig config;

            config.path = ".";
            config.flags = ImGuiFileDialogFlags_ConfirmOverwrite;
            ImGuiFileDialog::Instance()->OpenDialog("Save Graph", "Choose File", ".txt", config);
        }
        else
        {
            auto status = save(_filename);
        }
    }

    void openFile()
    {
        IGFD::FileDialogConfig config;

        config.path = ".";
        ImGuiFileDialog::Instance()->OpenDialog("Open Graph", "Choose File", ".txt", config);
    }

    void saveFileAs()
    {
        IGFD::FileDialogConfig config;

        config.path = ".";
        config.flags = ImGuiFileDialogFlags_ConfirmOverwrite;
        ImGuiFileDialog::Instance()->OpenDialog("Save Graph", "Choose File", ".txt", config);
    }

    void show()
    {
        // Update timer context
        current_time_seconds = timeSinceInit();

        auto flags = ImGuiWindowFlags_MenuBar;

        // The node editor window
        ImGui::Begin("dag node editor", NULL, flags);

        if (ImGui::BeginMenuBar())
        {
            if (ImGui::BeginMenu("File"))
            {
                ImGui::SetNextItemShortcut(ImGuiMod_Ctrl | ImGuiKey_O);
                if (ImGui::MenuItem("Open...", "Ctrl+O"))
                {
                    openFile();
                }
                ImGui::SetNextItemShortcut(ImGuiMod_Ctrl | ImGuiKey_S);
                if (ImGui::MenuItem("Save", "Ctrl+S"))
                {
                    saveFile();
                }
                ImGui::SetNextItemShortcut(ImGuiMod_Ctrl | ImGuiKey_A);
                if (ImGui::MenuItem("Save As...", "Ctrl+A"))
                {
                    saveFileAs();
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Mini-map"))
            {
                const char* names[] = {
                    "Top Left",
                    "Top Right",
                    "Bottom Left",
                    "Bottom Right",
                };
                int locations[] = {
                    ImNodesMiniMapLocation_TopLeft,
                    ImNodesMiniMapLocation_TopRight,
                    ImNodesMiniMapLocation_BottomLeft,
                    ImNodesMiniMapLocation_BottomRight,
                };

                for (int i = 0; i < 4; i++)
                {
                    bool selected = minimap_location_ == locations[i];
                    if (ImGui::MenuItem(names[i], NULL, &selected))
                        minimap_location_ = locations[i];
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Style"))
            {
                if (ImGui::MenuItem("Classic"))
                {
                    ImGui::StyleColorsClassic();
                    ImNodes::StyleColorsClassic();
                }
                if (ImGui::MenuItem("Dark"))
                {
                    ImGui::StyleColorsDark();
                    ImNodes::StyleColorsDark();
                }
                if (ImGui::MenuItem("Light"))
                {
                    ImGui::StyleColorsLight();
                    ImNodes::StyleColorsLight();
                }
                ImGui::EndMenu();
            }

            ImGui::EndMenuBar();
        }

        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O))
        {
            openFile();
        }

        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S))
        {
            saveFile();
        }

        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_A))
        {
            saveFileAs();
        }
        // This must be unconditional to prevent flickering or delayed opening of dialogue
        if (ImGuiFileDialog::Instance()->Display("Open Graph")) { // => will show a dialog
            if (ImGuiFileDialog::Instance()->IsOk()) { // action if OK
                std::string filePathName = ImGuiFileDialog::Instance()->GetFilePathName();
                std::string filePath = ImGuiFileDialog::Instance()->GetCurrentPath();
                auto status = load(filePathName);
                // action
            }

            // close
            ImGuiFileDialog::Instance()->Close();
        }

        if (ImGuiFileDialog::Instance()->Display("Save Graph")) { // => will show a dialog
            if (ImGuiFileDialog::Instance()->IsOk()) { // action if OK
                std::string filePathName = ImGuiFileDialog::Instance()->GetFilePathName();
                std::string filePath = ImGuiFileDialog::Instance()->GetCurrentPath();
                save(filePathName);
            }

            // close
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::TextUnformatted("Edit the color of the output color window using nodes.");
        ImGui::BeginTable("top",3);
        ImGui::TableSetupColumn("help");
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted("A -- add node");
        ImGui::TextUnformatted("X -- delete selected node or link");
        ImGui::TextUnformatted("G -- group selected nodes");
        ImGui::TextUnformatted("T -- create template from selected node");
        {
            const int num_selected = ImNodes::NumSelectedNodes();
//            if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) && num_selected == 1 && ImGui::IsKeyReleased(ImGuiKey_T))
            if (ImGui::Shortcut(ImGuiMod_Ctrl|ImGuiKey_T))
            {
                bool open = true;
                std::cerr << "Creating a template\n";
                ImGui::OpenPopup("Create template");
                ImVec2 center = ImGui::GetMainViewport()->GetCenter();
                ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
                // ImGui::OpenPopup("Delete?");
                // if (ImGui::BeginPopupModal("Delete?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
                // {
                //     ImGui::Text("All those beautiful files will be deleted.\nThis operation cannot be undone!");
                //     ImGui::Separator();
                //
                //     //static int unused_i = 0;
                //     //ImGui::Combo("Combo", &unused_i, "Delete\0Delete harder\0");
                //
                //     static bool dont_ask_me_next_time = false;
                //     ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
                //     ImGui::Checkbox("Don't ask me next time", &dont_ask_me_next_time);
                //     ImGui::PopStyleVar();
                //
                //     if (ImGui::Button("OK", ImVec2(120, 0))) { ImGui::CloseCurrentPopup(); }
                //     ImGui::SetItemDefaultFocus();
                //     ImGui::SameLine();
                //     if (ImGui::Button("Cancel", ImVec2(120, 0))) { ImGui::CloseCurrentPopup(); }
                //     ImGui::EndPopup();
                // }
            }

        }
        ImGui::TableSetColumnIndex(1);
//        ImGui::TableSetupColumn("nodes");
        ImGui::TableNextRow();
        if (ImGui::Checkbox("emulate_three_button_mouse", &emulate_three_button_mouse))
        {
            ImNodes::GetIO().EmulateThreeButtonMouse.Modifier =
                emulate_three_button_mouse ? &ImGui::GetIO().KeyAlt : NULL;
        }

        ImNodes::BeginNodeEditor();

        // Handle new nodes
        // These are driven by the user, so we place this code before rendering the nodes
        {
            const bool open_popup = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
                                    ImNodes::IsEditorHovered() && ImGui::IsKeyReleased(ImGuiKey_A);

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.f, 8.f));
            if (!ImGui::IsAnyItemHovered() && open_popup)
            {
                ImGui::OpenPopup("add node");
            }

            if (ImGui::BeginPopup("add node"))
            {
                const ImVec2 click_pos = ImGui::GetMousePosOnOpeningCurrentPopup();

                int i = 0;
                nodeEditor_.eachClass([this,&i](const std::string& className, dagbase::Node& node) {
                    ImGui::PushID(i++);
                    if (ImGui::MenuItem(className.c_str()))
                    {
                        auto status = dag::createNode(_cmdSys,className, node.name());
                        if (status.status == dagbase::Status::StatusCode::STATUS_OK)
                        {
                            nodeEditor_.activeGraph()->node(std::get<dagbase::NodeID>(status.result.value()))->setPosition(ImGui::GetMousePos()[0], ImGui::GetMousePos()[1]);
                            ImNodes::SetNodeScreenSpacePos(std::get<dagbase::NodeID>(status.result.value()),ImGui::GetCursorScreenPos());
//                            graph_.addNode(created);
                        }
                    }
                    ImGui::PopID();
                    return true;
                    });
                ImGui::EndPopup();

            }
            ImGui::PopStyleVar();
        }

        // Draw all the nodes
        nodeEditor_.eachNode([this](dagbase::Node* node) {
            ImNodes::BeginNode(node->id());
            ImNodes::BeginNodeTitleBar();
            bool isGraph = strcmp(node->className(), "GraphNode" )==0;
            if (isGraph)
                ImGui::PushFont(_boldFont);
            ImGui::TextUnformatted(node->name().c_str());
            if (isGraph)
                ImGui::PopFont();
            ImNodes::EndNodeTitleBar();
            ImGui::TextUnformatted(std::to_string(node->id()).c_str());
            ImGui::Dummy(ImVec2(100.0f, 0.0f));
            ImGui::Spacing();
            
            for (std::size_t portIndex = 0; portIndex < node->totalPorts(); ++portIndex)
            {
                auto port = node->dynamicPort(portIndex);
                std::string label = port->name() + "(" + std::to_string(port->id()) + ")";
                switch (port->dir())
                {
                case dagbase::PortDirection::DIR_OUT:
                    ImNodes::BeginOutputAttribute(port->id());
                    ImGui::Indent(100.0f - ImGui::CalcTextSize(label.c_str())[0]);
                    ImGui::TextUnformatted(label.c_str());
                    ImNodes::EndOutputAttribute();
                    break;
                case dagbase::PortDirection::DIR_IN:
                    ImNodes::BeginInputAttribute(port->id());
                    ImGui::TextUnformatted(label.c_str());
                    ImNodes::EndInputAttribute();
                    break;
                case dagbase::PortDirection::DIR_INTERNAL:
                    ImNodes::BeginStaticAttribute(port->id());
                    ImGui::TextUnformatted(label.c_str());
                    ImNodes::EndStaticAttribute();
                    break;
                default:
                    break;
                }
            }
            ImNodes::EndNode();

            return true;
            });
        
        nodeEditor_.eachSignalPath([](dagbase::SignalPath* signalPath) {
            ImNodes::Link(signalPath->id(), signalPath->source()->id(), signalPath->dest()->id());
            return true;
            });
        //for (const auto& edge : graph_.edges())
        //{
        //    // If edge doesn't start at value, then it's an internal edge, i.e.
        //    // an edge which links a node's operation to its input. We don't
        //    // want to render node internals with visible links.
        //    if (graph_.node(edge.from).type != NodeType::value)
        //        continue;

        //    ImNodes::Link(edge.id, edge.from, edge.to);
        //}

        ImNodes::MiniMap(0.2f, minimap_location_);
        ImNodes::EndNodeEditor();

        // Handle new links
        // These are driven by Imnodes, so we place the code after EndNodeEditor().

        {
            int start_attr, end_attr;
            if (ImNodes::IsLinkCreated(&start_attr, &end_attr))
            {
                dag::connect(_cmdSys, dagbase::PortID(start_attr), dagbase::PortID(end_attr));
            }
        }

        // Handle deleted links

        {
            int link_id;
            if (ImNodes::IsLinkDestroyed(&link_id))
            {
                dag::disconnect(_cmdSys, dagbase::SignalPathID(link_id));
            }
        }

        {
            const int num_selected = ImNodes::NumSelectedLinks();
            if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) && num_selected > 0 && ImGui::IsKeyReleased(ImGuiKey_X))
            {
                static std::vector<int> selected_links;
                selected_links.resize(static_cast<size_t>(num_selected));
                ImNodes::GetSelectedLinks(selected_links.data());
                for (const int edge_id : selected_links)
                {
                    dag::disconnect(_cmdSys, dagbase::SignalPathID(edge_id));
                }
            }
        }
        {
            const int num_selected = ImNodes::NumSelectedNodes();
            if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) && num_selected > 0 && ImGui::IsKeyReleased(ImGuiKey_X))
            {
                static std::vector<int> selected_nodes;
                selected_nodes.resize(static_cast<size_t>(num_selected));
                ImNodes::GetSelectedNodes(selected_nodes.data());
                for (const int node_id : selected_nodes)
                {
                    dag::deleteNode(_cmdSys, dagbase::NodeID(node_id));
                }
            }
        }
        if (ImGui::BeginPopupModal("Create template", nullptr,ImGuiWindowFlags_AlwaysAutoResize))
        {
            static char buf[256];
            //abuf[0] = '\0';
            ImGui::InputText("Template name", buf, 256);
            if (ImGui::Button("OK", ImVec2(100.0f, 0.0f)))
            {
                std::string className = buf;

                dag::createTemplate(_cmdSys, className);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SetItemDefaultFocus();
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120, 0)))
            {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (_restoreNodePositions)
        {
            restoreNodePositions();
            _restoreNodePositions = false;
        }

        {
            nodeEditor_.eachNode([](dagbase::Node* node) {
                auto pos = ImNodes::GetNodeScreenSpacePos(node->id());
                node->setPosition(pos.x, pos.y);
                return true;
            });
        }

        {
            const int num_selected = ImNodes::NumSelectedNodes();
            dag::NodeIDArray newSelection;
            std::vector<int> selected_nodes;
            if (num_selected>0)
            {
                selected_nodes.resize(static_cast<size_t>(num_selected));
                ImNodes::GetSelectedNodes(selected_nodes.data());
            }
            for (auto node_id : selected_nodes)
            {
                newSelection.emplace_back(node_id);
            }
            if (newSelection != _selection)
            {
                dag::select(_cmdSys, dag::NodeEditorInterface::SELECTION_SET, newSelection);
                _selection = newSelection;
            }
        }

        if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) && ImGui::IsKeyReleased(ImGuiKey_D))
        {
            nodeEditor_.activeGraph()->debug();
        }

        if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) && ImGui::IsKeyReleased(ImGuiKey_C))
        {
            dag::copyNode(_cmdSys);
        }

        if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) && ImGui::IsKeyReleased(ImGuiKey_G))
        {
            if (ImNodes::NumSelectedNodes() > 0)
            {
                auto status = dag::createChild(_cmdSys);
                auto nodeId = std::get<dagbase::NodeID>(status.result.value());
                auto node = nodeEditor_.activeGraph()->node(nodeId);
                ImVec2 pos;
                pos.x = node->position()[0];
                pos.y = node->position()[1];
                ImNodes::SetNodeScreenSpacePos(nodeId, pos);
            }
        }

        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            const int num_selected = ImNodes::NumSelectedNodes();

            if (num_selected == 1)
            {
                // Save the positions of all Nodes
                saveNodePositions();
                dag::browseDown(_cmdSys);
                restoreNodePositions();
            }
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            saveNodePositions();
            dag::browseUp(_cmdSys);
            // Restore the positions of all nodes
            restoreNodePositions();
        }

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(2);
        // Allow a single selection to be edited
        if (ImNodes::NumSelectedNodes() == 1)
        {
            int selectedNodeId{ -1 };
            ImNodes::GetSelectedNodes(&selectedNodeId);
            propertyEditor_.editNode(nodeEditor_.activeGraph()->node(dagbase::NodeID(selectedNodeId)));
        }
        this->propertyEditor_.show();
        ImGui::EndTable();
        ImGui::End();
        // The color output window
        const ImU32 color =
            root_node_id_ != -1 ? evaluate(*nodeEditor_.activeGraph(), root_node_id_) : IM_COL32(255, 20, 147, 255);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, color);
        ImGui::Begin("output color");
        ImGui::End();
        ImGui::PopStyleColor();
    }

    void saveNodePositions()
    {
        nodeEditor_.eachNode([](dagbase::Node* node) {
            auto pos = ImNodes::GetNodeScreenSpacePos(node->id());
            node->setPosition(pos.x, pos.y);
            return true;
        });
    }

    void setInitTick(std::chrono::high_resolution_clock::time_point tick)
    { 
        initTick_ = tick;
    }

    double timeSinceInit() 
    {
        const auto interval = std::chrono::duration_cast<std::chrono::seconds>
                              (std::chrono::high_resolution_clock::now() - initTick_);

        return interval.count();
    }
private:
    dagbase::CommandSystem _cmdSys;
    dagbase::NodeID        root_node_id_;
    ImNodesMiniMapLocation minimap_location_;
    std::chrono::high_resolution_clock::time_point initTick_;
    dag::NodeEditorLive nodeEditor_;
    propertyeditor::NodePropertyInspector propertyEditor_;
    ImFont* _regularFont{nullptr};
    ImFont* _boldFont{nullptr};
    std::string _filename;
    bool _restoreNodePositions{false};
    dag::NodeIDArray _selection;
    dagbase::Status save(const std::string& filename)
    {
        dagbase::Lua lua;
        auto status = dag::serialise(_cmdSys,filename, dag::NodeEditorLive::SERIALISE_FLAT);
        if (status.status != dagbase::Status::STATUS_OK)
        {
            if (ImGui::BeginPopup("SaveFailure"))
            {
                ImGui::TextUnformatted(dagbase::Status::statusCodeToString(status.status));
                ImGui::EndPopup();
            }
        }
        else
        {
            _filename = filename;
        }
        return status;
    }

    dagbase::Status load(const std::string& filename)
    {
        auto status = dag::deserialise(_cmdSys,filename, dag::NodeEditorLive::SERIALISE_FLAT);
        if (status.status == dagbase::Status::STATUS_OK)
        {
            ImNodes::ClearNodeSelection();
            propertyEditor_.editNode(nullptr);
            _restoreNodePositions = true;
        }
        return status;
    }
};

static DagNodeEditor color_editor;
} // namespace

void NodeEditorInitialize()
{
    ImNodesIO& io = ImNodes::GetIO();
    io.LinkDetachWithModifierClick.Modifier = &ImGui::GetIO().KeyCtrl;
    color_editor.setInitTick(std::chrono::high_resolution_clock::now());
    color_editor.loadFonts();
}

void NodeEditorShow() { color_editor.show(); }

void NodeEditorShutdown() {}
} // namespace example
