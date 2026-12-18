#include <iostream>

#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS

#include <fstream>
#include <queue>
#include <vulkan/vulkan_raii.hpp>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>


#ifdef NDEBUG
    constexpr bool enableValidationLayers = false;
#else
constexpr bool enableValidationLayers = true;
#endif

unsigned DebugCallback(vk::DebugUtilsMessageSeverityFlagsEXT::BitsType message_severity, vk::DebugUtilsMessageTypeFlagsEXT message_types, vk::DebugUtilsMessengerCallbackDataEXT const * p_callback_data, void * p_user_data) {
    return 1;
}

static std::vector<char> readFile(const std::string &path) {
    std::ifstream file ( path,std::ios::binary |std::ios::ate);
    if (!file.is_open()) {
        throw std::runtime_error("failed to open shader");
    }

    std::vector<char> buffer(file.tellg());

    file.seekg(0);
    file.read(buffer.data(),static_cast<std::streamsize>(buffer.size()));
    file.close();

    return buffer;
}




class Triangle {
public:
    void Run() {
        InitWindow();
        InitVulkan();
        MainLoop();
        CleanUp();
    }

private:
    const std::vector<char const*> validationLayers = {
        "VK_LAYER_KHRONOS_validation"
    };

    bool FrameBufferResized = false;

    static void FrameBuffersUpdateCallback(GLFWwindow * window, int width, int height) {
        auto app = reinterpret_cast<Triangle*>(glfwGetWindowUserPointer(window));
        app->FrameBufferResized = true;
    }

    GLFWwindow* window = nullptr;
    vk::raii::Context context;
    vk::raii::Instance instance = nullptr;
    vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
    vk::raii::PhysicalDevice physicalDevice = nullptr;
    vk::raii::SurfaceKHR surface = nullptr;
    vk::raii::Device logicalDevice = nullptr;
    vk::raii::SwapchainKHR swapChain = nullptr;
    std::vector<vk::Image> swapChainImages;
    std::vector<vk::raii::ImageView> swapChainImageViews;
    vk::SurfaceFormatKHR swapChainSurfaceFormat;
    vk::raii::Pipeline pipeline = nullptr;
    uint32_t graphicsQueueIndex = 0;
    vk::raii::Queue graphicsQueue = nullptr;

    std::vector<const char*> requiredDeviceExts = {
        vk::KHRSwapchainExtensionName
    };

    void InitWindow() {
        if (!glfwInit()) {
            throw std::runtime_error("failed to initialize glfw");
        }

        glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE,GLFW_TRUE);

        window = glfwCreateWindow( 800,800,"TRIANGLE",nullptr,nullptr);
        glfwSetWindowUserPointer(window, this);
        glfwSetFramebufferSizeCallback(window,FrameBuffersUpdateCallback);
    }

    void CreateSurface() {
        VkSurfaceKHR cSurface;
        auto res = glfwCreateWindowSurface(*instance,window,nullptr,&cSurface);
        if (res != VkResult::VK_SUCCESS) {
            throw std::runtime_error("failed to create window surface!");
        }

        surface = vk::raii::SurfaceKHR(instance,cSurface);
    }

    void CreateInstance() {
        vk::ApplicationInfo appInfo{
            .pApplicationName = "Test",
            .apiVersion = vk::ApiVersion13,
        };




        std::vector<const char *> requiredLayers;
        if (enableValidationLayers) {
            requiredLayers.assign(validationLayers.begin(),validationLayers.end());
        }

        //validation layers
        auto availableLayers = context.enumerateInstanceLayerProperties();
        auto unsupportedLayersIter = std::ranges::find_if(requiredLayers,
            [&availableLayers](const char * &requiredLayer) {

                return std::ranges::none_of(availableLayers, [requiredLayer] (vk::LayerProperties const &layerProp) {
                    //std::cout<< layerProp.layerName<<std::endl;
                    return strcmp(layerProp.layerName,requiredLayer) == 0;
                });
            }
            );

        if (unsupportedLayersIter != requiredLayers.end()) {
            throw std::runtime_error("Required layer is not supported " + std::string(*unsupportedLayersIter));
        }

        // extensions


        uint32_t extCount;
        auto glfwExtensions = glfwGetRequiredInstanceExtensions( &extCount);

        std::cout << "printing extensions . count : " << extCount <<std::endl;
        for (int i = 0; i < extCount; ++i) {
            std::cout<<glfwExtensions[i] <<std::endl;

        }

        std::vector<const char*> requiredExtensions( glfwExtensions,glfwExtensions + extCount);

        std::vector<vk::ExtensionProperties> supportedExtensions = context.enumerateInstanceExtensionProperties();
        /*
        std::cout << "Printing Available extensions : "  <<std::endl;
        for (vk::ExtensionProperties & vk_extension_properties : supportedExtensions) {
            std::cout<<vk_extension_properties.extensionName<<std::endl;
        }*/

        //loop through all the required extensions
        auto unsupported =std::ranges::find_if( requiredExtensions,[&supportedExtensions](const  char*  reqExt) {
            //check if the reqExt is not in the supported list
                return std::ranges::none_of( supportedExtensions,[reqExt](const vk::ExtensionProperties& suppExt) {
                    return strcmp(suppExt.extensionName,reqExt) == 0;
                });
        });

        if (unsupported != requiredExtensions.end()) {
            throw std::runtime_error("needed extension not supported " + std::string(*unsupported));
        }
        vk::InstanceCreateInfo createInfo{
            .pApplicationInfo = &appInfo,
            .enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
            .ppEnabledLayerNames = requiredLayers.data(),
            .enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size()),
            .ppEnabledExtensionNames = requiredExtensions.data(),
        };

        instance = vk::raii::Instance(context, createInfo);
    }


    void SetupDebugLogger() {
        if constexpr (!enableValidationLayers) return;

        vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(
            vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
            vk::DebugUtilsMessageSeverityFlagBitsEXT::eError
        );

        vk::DebugUtilsMessageTypeFlagsEXT typeFlag(
            vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
            vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance |
            vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation
            );

        vk::DebugUtilsMessengerCreateInfoEXT createInfo{
            .messageSeverity = severityFlags,
            .messageType =typeFlag,
            .pfnUserCallback = &DebugCallback
        };

        debugMessenger = instance.createDebugUtilsMessengerEXT( createInfo);

    }
    bool IsDeviceSuitable(vk::PhysicalDevice device) {
        std::vector<vk::QueueFamilyProperties> queueFamilyProperties = device.getQueueFamilyProperties();
        bool supportsGraphics = std::ranges::any_of(queueFamilyProperties,[](const vk::QueueFamilyProperties& prop) {
           return static_cast<bool>(prop.queueFlags & vk::QueueFlagBits::eGraphics);
        });

        if (!supportsGraphics) {
            return false;
        }

        // check extensions , for now only swapchain


        auto availableExtensions = device.enumerateDeviceExtensionProperties();
        bool supportsAllReqExts = std::ranges::all_of( requiredDeviceExts,
            [&availableExtensions](const char* &reqExt) {
                return std::ranges::any_of(availableExtensions,
                    [&reqExt](vk::ExtensionProperties& prop) {
                        return strcmp(reqExt,prop.extensionName)==0;
                    }
                );
            }
        );

        if (!supportsAllReqExts) {
            return false;
        }

        //check features
        auto features = device.getFeatures2<vk::PhysicalDeviceFeatures2,
                                                    vk::PhysicalDeviceVulkan11Features,
                                                    vk::PhysicalDeviceVulkan13Features,
                                                    vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
        >();

        bool supportsFeatures = features.get<vk::PhysicalDeviceVulkan11Features>().shaderDrawParameters &&
            features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
                features.get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;


        if (!supportsFeatures) {
            return false;
        }

        return true;


    }

    void PickPhysicalDevice() {
        std::vector<vk::raii::PhysicalDevice> devices = instance.enumeratePhysicalDevices();

        if (devices.empty()) {
            throw std::runtime_error("Either you don't have a graphics card or i fucked up");
        }

        vk::raii::PhysicalDevice chosenDevice = nullptr;

        for (vk::raii::PhysicalDevice & dev : devices) {
            vk::PhysicalDeviceProperties properties = dev.getProperties();

            if (IsDeviceSuitable( dev)) {
                if (properties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu)
                    chosenDevice = dev;
            }
        }

        if (chosenDevice == nullptr) {
            throw std::runtime_error("failed to fine a suitable gpu ");
        }

        physicalDevice = chosenDevice;


        std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();
        uint32_t selectedQueue = ~0;
        for (uint32_t i = 0; i< queueFamilyProperties.size();i++) {
            bool suppGraphics = static_cast<bool>(queueFamilyProperties[i].queueFlags & vk::QueueFlagBits::eGraphics);
            bool suppSurface = physicalDevice.getSurfaceSupportKHR(i,surface);

            if (suppGraphics  && suppSurface) {
                selectedQueue = i;
                break;
            }

        }

        if (selectedQueue == ~0) {
            throw std::runtime_error("Couldn't find a queue for graphics and presentaion");
        }


        //needed features again, there should be way to link this adn the check
        vk::StructureChain<vk::PhysicalDeviceFeatures2,
        vk::PhysicalDeviceVulkan11Features,
        vk::PhysicalDeviceVulkan13Features,
        vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain = {
            vk::PhysicalDeviceFeatures2{},
            vk::PhysicalDeviceVulkan11Features{.shaderDrawParameters = true},
            vk::PhysicalDeviceVulkan13Features{
                .synchronization2 = true,
                .dynamicRendering = true,
            },
            vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT {.extendedDynamicState = true}
        };


        constexpr float queuePriority = .5f;
        vk::DeviceQueueCreateInfo deviceQueueCreateInfo {
            .queueFamilyIndex = selectedQueue,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority

        };

        vk::DeviceCreateInfo deviceCreateInfo{
            .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
            .queueCreateInfoCount = 1,
            .pQueueCreateInfos = &deviceQueueCreateInfo,
            .enabledExtensionCount = static_cast<uint32_t>(requiredDeviceExts.size()),
            .ppEnabledExtensionNames = requiredDeviceExts.data()
        };

        logicalDevice = vk::raii::Device ( physicalDevice,deviceCreateInfo);
        graphicsQueueIndex = selectedQueue;
        graphicsQueue =vk::raii::Queue(logicalDevice,selectedQueue,0);
    }

    vk::SurfaceFormatKHR GetSwapSurfaceFormat( std::vector<vk::SurfaceFormatKHR> &availableFormats) {
        if (availableFormats.empty()) {
            throw std::runtime_error("no format available");
        }

        for (const vk::SurfaceFormatKHR& format: availableFormats) {
            if (format.format == vk::Format::eB8G8R8A8Srgb && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
                return format;
            }
        }
        return availableFormats[0];
    }

    vk::PresentModeKHR GetSwapPresentMode(std::vector<vk::PresentModeKHR> &availableModes) {
        return vk::PresentModeKHR::eFifo;
    }

    vk::Extent2D ChooseSwapExtent(const vk::SurfaceCapabilitiesKHR & capabilities) {
        if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
            //if either value is not max it means we don't get a say in the size
            return capabilities.currentExtent;
        }

        int width,height;
        glfwGetFramebufferSize( window,&width,&height);

        const vk::Extent2D extents(
            std::clamp<uint32_t>( width,capabilities.minImageExtent.width,capabilities.maxImageExtent.width),
            std::clamp<uint32_t>( height,capabilities.minImageExtent.height,capabilities.maxImageExtent.height)
            );
        return extents;
    }

    uint32_t ChooseSwapchainImageCount(vk::SurfaceCapabilitiesKHR& surfaceCapabilities) {
        uint32_t minImageCount = std::max(3u, surfaceCapabilities.minImageCount);

        if ( minImageCount > surfaceCapabilities.maxImageCount) {
            minImageCount = surfaceCapabilities.maxImageCount;
        }

        return minImageCount;
    }

    vk::Extent2D extents;
    void CreateSwapChain() {
        vk::SurfaceCapabilitiesKHR surfaceCapabilities = physicalDevice.getSurfaceCapabilitiesKHR(surface);
        std::vector<vk::SurfaceFormatKHR> availableFormats = physicalDevice.getSurfaceFormatsKHR(surface);
        std::vector<vk::PresentModeKHR> availablePresentModes = physicalDevice.getSurfacePresentModesKHR(surface);

        swapChainSurfaceFormat = GetSwapSurfaceFormat(availableFormats);

        extents = ChooseSwapExtent(surfaceCapabilities);

        uint32_t swapImageCount = ChooseSwapchainImageCount(surfaceCapabilities);

        vk::SwapchainCreateInfoKHR swapChainCreateInfo{
            .surface =  surface,
            .minImageCount = swapImageCount,
            .imageFormat = swapChainSurfaceFormat.format,
            .imageColorSpace = swapChainSurfaceFormat.colorSpace,
            .imageExtent = extents,
            .imageArrayLayers = 1,
            .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
            .imageSharingMode = vk::SharingMode::eExclusive,
            .preTransform = surfaceCapabilities.currentTransform,
            .compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
            .presentMode = GetSwapPresentMode(availablePresentModes),
            .clipped = true

        };

        swapChain = vk::raii::SwapchainKHR ( logicalDevice,swapChainCreateInfo);

        swapChainImages = swapChain.getImages();

        std::cout << "Swap chain created successfully" <<std::endl;
    }
    void CreateImageViews()
    {
        assert(swapChainImageViews.empty());

        vk::ImageViewCreateInfo imageViewCreateInfo{ .viewType         = vk::ImageViewType::e2D,
                                                     .format           = swapChainSurfaceFormat.format,
                                                     .subresourceRange = { vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1 } };

        imageViewCreateInfo.components = {
            vk::ComponentSwizzle::eIdentity,
            vk::ComponentSwizzle::eIdentity,
            vk::ComponentSwizzle::eIdentity,
            vk::ComponentSwizzle::eIdentity,
        };

        imageViewCreateInfo.subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1};

        for (auto image : swapChainImages) {
            imageViewCreateInfo.image = image;
            swapChainImageViews.emplace_back(logicalDevice,imageViewCreateInfo);
        }
    }

    struct Vertex {
        glm::vec2 pos;
        glm::vec3 color;

        static vk::VertexInputBindingDescription GetBindingDescription() {
            return vk::VertexInputBindingDescription{
                .binding = 0,
                .stride = sizeof(Vertex),
                .inputRate = vk::VertexInputRate::eVertex,
            };
        }

        static std::array<vk::VertexInputAttributeDescription,2> GetAttributeDescription() {
            return {
                vk::VertexInputAttributeDescription{
                    .location = 0,
                    .binding = 0,
                    .format = vk::Format::eR32G32Sfloat,
                    .offset = offsetof(Vertex,pos)
                },
                vk::VertexInputAttributeDescription{
                    .location =  1,
                    .binding = 0,
                    .format = vk::Format::eR32G32B32Sfloat,
                    .offset = offsetof(Vertex,color)
                }
            };
        }
    };

    const std::vector<Vertex> vertices = {
        { { 0.5f,0.5f},{1.0f,0.0f,0.0f}},
        { { 0.5f,-0.5f},{0.0f,1.0f,0.0f}},
        { { -0.5f,-0.5f},{0.0f,0.0f,1.0f}},
        { { -0.5f,0.5f},{1.0f,1.0f,1.0f}},
    };

    const std::vector<uint32_t> indices = {1,2,3,1,3,0};

    std::pair<vk::raii::Buffer, vk::raii::DeviceMemory> CreateBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage,vk::MemoryPropertyFlags properties) {
        vk::BufferCreateInfo bufferCreateInfo{
            .size = size,
            .usage = usage,
            .sharingMode = vk::SharingMode::eExclusive,
        };

        vk::raii::Buffer buffer(logicalDevice,bufferCreateInfo);
        vk::MemoryRequirements memRequirements = buffer.getMemoryRequirements();

        auto memoryType = findMemoryType( memRequirements.memoryTypeBits,properties);
        vk::MemoryAllocateInfo memAllocInfo{
            .allocationSize = memRequirements.size,
            .memoryTypeIndex = memoryType,
        };

        vk::raii::DeviceMemory deviceMemory( logicalDevice,memAllocInfo);

        buffer.bindMemory(*deviceMemory,0);
        return {std::move(buffer),std::move(deviceMemory)};
    }

    void CreateGraphicsPipeline() {
        auto shaderBytes = readFile("shaders/slang.spv");

        vk::ShaderModuleCreateInfo createInfo{
            .codeSize = shaderBytes.size() * sizeof(char),
            .pCode = reinterpret_cast<const uint32_t*>(shaderBytes.data()),
        };

        vk::raii::ShaderModule shaderModule( logicalDevice,createInfo);


        vk::PipelineShaderStageCreateInfo vertShaderStageInfo {
            .stage = vk::ShaderStageFlagBits::eVertex,
            .module = shaderModule,
            .pName = "vertMain"
        };

        vk::PipelineShaderStageCreateInfo fragShaderStageInfo {
            .stage = vk::ShaderStageFlagBits::eFragment,
            .module = shaderModule,
            .pName = "fragMain"
        };

        vk::PipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo,fragShaderStageInfo};

        std::vector<vk::DynamicState> dynamicStates = {vk::DynamicState::eViewport,vk::DynamicState::eScissor};

        vk::PipelineDynamicStateCreateInfo dynamicStateInfo{
             .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
            .pDynamicStates = dynamicStates.data()
        };

        auto bindingDescription = Vertex::GetBindingDescription();
        auto attributeDescription = Vertex::GetAttributeDescription();

        vk::PipelineVertexInputStateCreateInfo vertexInputInfo{
            .vertexBindingDescriptionCount = 1,
            .pVertexBindingDescriptions = &bindingDescription,
            .vertexAttributeDescriptionCount = 2,
            .pVertexAttributeDescriptions = attributeDescription.data(),
        };
        vk::PipelineInputAssemblyStateCreateInfo inputAssembly{.topology = vk::PrimitiveTopology::eTriangleList};
        vk::PipelineViewportStateCreateInfo viewportState{.viewportCount = 1, .scissorCount = 1};

        vk::PipelineRasterizationStateCreateInfo rasterizer{
            .depthClampEnable = false,
            .rasterizerDiscardEnable = false,
            .polygonMode = vk::PolygonMode::eFill,
            .cullMode =  vk::CullModeFlagBits::eNone,
            .frontFace =  vk::FrontFace::eClockwise,
            .depthBiasEnable = false,
            .lineWidth = 1.0f
        };
        vk::PipelineMultisampleStateCreateInfo multisampling{
            .rasterizationSamples = vk::SampleCountFlagBits::e1,
            .sampleShadingEnable = vk::False
        };


        vk::PipelineColorBlendAttachmentState colorBlendAttachment{
            .blendEnable    = vk::False,
            .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
        };

        vk::PipelineColorBlendStateCreateInfo colorBlending{
            .logicOpEnable = false,
            .logicOp =  vk::LogicOp::eCopy,
            .attachmentCount =  1,
            .pAttachments = &colorBlendAttachment,
        };

        vk::raii::PipelineLayout pipelineLayout = nullptr;
        vk::PipelineLayoutCreateInfo pipelineLayoutInfo{.setLayoutCount = 0, .pushConstantRangeCount = 0};

        pipelineLayout = vk::raii::PipelineLayout(logicalDevice, pipelineLayoutInfo);

        vk::PipelineRenderingCreateInfo pipelineRenderingCreateInfo{
            .colorAttachmentCount = 1,
            .pColorAttachmentFormats = &swapChainSurfaceFormat.format,
        };

        vk::StructureChain<vk::GraphicsPipelineCreateInfo,vk::PipelineRenderingCreateInfo> pipelinCreateInfoChain = {
            vk::GraphicsPipelineCreateInfo{
                .stageCount = 2,
                .pStages = shaderStages,
                .pVertexInputState = &vertexInputInfo,
                .pInputAssemblyState = &inputAssembly,
                .pViewportState = &viewportState,
                .pRasterizationState = &rasterizer,
                .pMultisampleState = &multisampling,
                .pColorBlendState = &colorBlending,
                .pDynamicState = &dynamicStateInfo,
                .layout = pipelineLayout,
                .renderPass = nullptr
            },
            pipelineRenderingCreateInfo
        };

        pipeline = vk::raii::Pipeline( logicalDevice,nullptr,pipelinCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>());
        std::cout << "Pipeline crated"<<std::endl;
    }

    void RecreateSwapChain() {

        int width=0,height=0;
        while (width ==0 || height ==0) {
            glfwGetFramebufferSize(window,&width,&height);
            glfwWaitEvents();
        }

        logicalDevice.waitIdle();

        std::cout<<"Recreating swap chain" <<std::endl;

        CleanupSwapChain();

        CreateSwapChain();
        CreateImageViews();
    }

    void CleanupSwapChain() {
        swapChainImageViews.clear();
        swapChain = nullptr;
    }

    vk::raii::CommandPool commandPool = nullptr;
    void CreateCommandPool() {
        vk::CommandPoolCreateInfo poolInfo{
            .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
            .queueFamilyIndex =  graphicsQueueIndex
        };
        commandPool = vk::raii::CommandPool(logicalDevice, poolInfo);
    }

    uint8_t frameIndex = 0;
    const uint8_t MAX_FRAMES_IN_FLIGHT =2;

    void TransitionImageLayout(
          uint32_t                imageIndex,
          vk::ImageLayout         old_layout,
          vk::ImageLayout         new_layout,
          vk::AccessFlags2        src_access_mask,
          vk::AccessFlags2        dst_access_mask,
          vk::PipelineStageFlags2 src_stage_mask,
          vk::PipelineStageFlags2 dst_stage_mask)
    {
        vk::ImageMemoryBarrier2 barrier = {
            .srcStageMask        = src_stage_mask,
            .srcAccessMask       = src_access_mask,
            .dstStageMask        = dst_stage_mask,
            .dstAccessMask       = dst_access_mask,
            .oldLayout           = old_layout,
            .newLayout           = new_layout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image               = swapChainImages[imageIndex],
            .subresourceRange    = {
                .aspectMask     = vk::ImageAspectFlagBits::eColor,
                .baseMipLevel   = 0,
                .levelCount     = 1,
                .baseArrayLayer = 0,
                .layerCount     = 1}
        };

        vk::DependencyInfo dependency_info = {
            .dependencyFlags         = {},
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers    = &barrier
        };
        commandBuffers[frameIndex].pipelineBarrier2(dependency_info);
    }

    std::vector<vk::raii::CommandBuffer> commandBuffers;
    void CreateCommandBuffers() {
        vk::CommandBufferAllocateInfo allocInfo {
            .commandPool = commandPool,
            .level = vk::CommandBufferLevel::ePrimary,
            .commandBufferCount = MAX_FRAMES_IN_FLIGHT
        };

        commandBuffers =vk::raii::CommandBuffers( logicalDevice,allocInfo);
    }




    void RecordCommandBuffer(uint32_t imageIndex) {
        auto& cmdBuff = commandBuffers[frameIndex];
        cmdBuff.begin({});
        TransitionImageLayout(imageIndex,vk::ImageLayout::eUndefined,vk::ImageLayout::eColorAttachmentOptimal,
            {}, vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput);

        vk::ClearValue clearColor = vk::ClearColorValue(0.0f,0.0f,0.0f,1.0f);

        vk::RenderingAttachmentInfo attachmentInfo  ={
            .imageView = swapChainImageViews[imageIndex],
            .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
            .loadOp = vk::AttachmentLoadOp::eClear,
            .storeOp = vk::AttachmentStoreOp::eStore,
            .clearValue = clearColor,

        };

        vk::RenderingInfo renderingInfo = {
            .renderArea = {
                .offset = {0,0},
                .extent =extents,
            },
            .layerCount =  1,
            .colorAttachmentCount = 1,
            .pColorAttachments =  &attachmentInfo
        };

        cmdBuff.beginRendering(renderingInfo);
        cmdBuff.bindPipeline(vk::PipelineBindPoint::eGraphics ,pipeline);
        cmdBuff.bindVertexBuffers2(0,*vertexBuffer,{0});
        cmdBuff.bindIndexBuffer(*indexBuffer,0,vk::IndexType::eUint32);
        cmdBuff.setViewport(0,vk::Viewport( 0.0f,0.0f,static_cast<float>(extents.width),static_cast<float>(extents.height)));
        cmdBuff.setScissor(0,vk::Rect2D(vk::Offset2D(0, 0), extents));
        cmdBuff.drawIndexed( indices.size(),1,0,0,0);
        cmdBuff.endRendering();

        TransitionImageLayout(imageIndex,vk::ImageLayout::eColorAttachmentOptimal,vk::ImageLayout::ePresentSrcKHR,
            vk::AccessFlagBits2::eColorAttachmentWrite,{},vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::PipelineStageFlagBits2::eBottomOfPipe);

        cmdBuff.end();

    }

    std::vector<vk::raii::Semaphore> presentCompleteSemaphore ;
    std::vector<vk::raii::Semaphore>  renderFinishedSemaphore ;
    std::vector<vk::raii::Fence>  drawFence ;

    void CreateSyncObjects()
    {
        for (int i = 0; i < swapChainImageViews.size(); ++i) {
            renderFinishedSemaphore.emplace_back(logicalDevice, vk::SemaphoreCreateInfo());
        }

        for (int i =0 ; i<2;i++) {
            presentCompleteSemaphore.emplace_back(logicalDevice, vk::SemaphoreCreateInfo());

            drawFence.emplace_back(logicalDevice, vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled});
        }
    }

    void DrawFrame() {
        auto fenceResult = logicalDevice.waitForFences(*drawFence[frameIndex],true, UINT64_MAX);
        if (fenceResult != vk::Result::eSuccess)
        {
            throw std::runtime_error("failed to wait for fence!");
        }

        auto [result,img] = swapChain.acquireNextImage(UINT64_MAX,presentCompleteSemaphore[frameIndex],nullptr);

        if (result == vk::Result::eErrorOutOfDateKHR) {
            RecreateSwapChain();
            return;
        }
        if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR)
        {
            assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
            throw std::runtime_error("failed to acquire swap chain image!");
        }
        logicalDevice.resetFences(*drawFence[frameIndex]);

        RecordCommandBuffer(img);
        graphicsQueue.waitIdle();

        vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
        const vk::SubmitInfo submitInfo{
            .waitSemaphoreCount = 1,
            .pWaitSemaphores = &*presentCompleteSemaphore[frameIndex],
            .pWaitDstStageMask = &waitDestinationStageMask,
            .commandBufferCount =  1,
            .pCommandBuffers = &*commandBuffers[frameIndex],
            .signalSemaphoreCount = 1,
            .pSignalSemaphores = &*renderFinishedSemaphore[img]
        };

        graphicsQueue.submit(submitInfo,*drawFence[frameIndex]);

        const vk::PresentInfoKHR presentInfoKHR{
            .waitSemaphoreCount = 1,
            .pWaitSemaphores = &*renderFinishedSemaphore[img],
            .swapchainCount = 1,
            .pSwapchains = &*swapChain,
            .pImageIndices = &img
        };
        result = graphicsQueue.presentKHR(presentInfoKHR);

        if (result==vk::Result::eSuboptimalKHR || result == vk::Result::eErrorOutOfDateKHR || FrameBufferResized) {
            FrameBufferResized = false;
            RecreateSwapChain();
        }else {
            assert(result == vk::Result::eSuccess);
        }

        frameIndex = (frameIndex +1) % MAX_FRAMES_IN_FLIGHT;

    }

    vk::raii::Buffer vertexBuffer = nullptr;
    vk::raii::DeviceMemory vertexBufferMemory = nullptr;
    vk::raii::Buffer indexBuffer = nullptr;
    vk::raii::DeviceMemory indexBufferMemory = nullptr;

    void CreateIndexBuffer() {
        vk::DeviceSize bufferSize = sizeof(indices[0]) * indices.size();
        auto [stagingBuff, stagingMemory] = CreateBuffer( bufferSize,vk::BufferUsageFlagBits::eTransferSrc,
           vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);


        void *data = stagingMemory.mapMemory(0,bufferSize);
        memcpy(data,indices.data(),bufferSize);
        stagingMemory.unmapMemory();

        std::tie( indexBuffer, indexBufferMemory) = CreateBuffer( bufferSize,
            vk::BufferUsageFlagBits::eTransferDst| vk::BufferUsageFlagBits::eIndexBuffer, vk::MemoryPropertyFlagBits::eDeviceLocal);

        CopyBuffer(stagingBuff,indexBuffer,bufferSize);
    }


    void CreateVertexBuffer() {
        vk::DeviceSize bufferSize = sizeof(vertices[0]) * vertices.size();
         auto [stagingBuff, stagingMemory] = CreateBuffer( bufferSize,vk::BufferUsageFlagBits::eTransferSrc,
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);


        void *data = stagingMemory.mapMemory(0,bufferSize);
        memcpy(data,vertices.data(),bufferSize);
        stagingMemory.unmapMemory();

        std::tie( vertexBuffer, vertexBufferMemory) = CreateBuffer( bufferSize,
            vk::BufferUsageFlagBits::eTransferDst| vk::BufferUsageFlagBits::eVertexBuffer, vk::MemoryPropertyFlagBits::eDeviceLocal);

        CopyBuffer(stagingBuff,vertexBuffer,bufferSize);
    }

    void CopyBuffer(const vk::raii::Buffer & stagingBuff, const vk::raii::Buffer & targetBuff, uint64_t size) {
        vk::CommandBufferAllocateInfo cmdBuffAllocInfo{
            .commandPool = commandPool,
            .level = vk::CommandBufferLevel::ePrimary,
            .commandBufferCount = 1,
        };
        vk::raii::CommandBuffer copyCommandBuffer = std::move  (logicalDevice.allocateCommandBuffers(cmdBuffAllocInfo).front());
        copyCommandBuffer.begin({
            .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit
        });

        copyCommandBuffer.copyBuffer(*stagingBuff,*targetBuff,vk::BufferCopy(0,0,size));

        copyCommandBuffer.end();

        graphicsQueue.submit(vk::SubmitInfo{
            .commandBufferCount = 1,
            .pCommandBuffers = &*copyCommandBuffer,

        },nullptr);
        graphicsQueue.waitIdle();
    }

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) {
        vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();
        for (int i = 0; i < memProperties.memoryTypeCount; ++i) {
            if ((typeFilter & (1 <<i)) && memProperties.memoryTypes[i].propertyFlags == properties) {
                return i;
            }
        }

        throw std::runtime_error("failed to find suitable memory type");
    }

    void InitVulkan() {
        CreateInstance();
        CreateSurface();
        PickPhysicalDevice();
        CreateSwapChain();
        CreateImageViews();
        CreateGraphicsPipeline();
        CreateCommandPool();
        CreateVertexBuffer();
        CreateIndexBuffer();
        CreateCommandBuffers();
        CreateSyncObjects();

    }



    void MainLoop() {
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            DrawFrame();
        }
    }

    void CleanUp() {
        glfwTerminate();
    }
};

int main() {


    try {
        Triangle app;
        app.Run();
    }catch (const std::exception& e) {
        std::cerr << e.what() <<std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;


}