#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>

void check(VkResult r){
 if(r!=VK_SUCCESS && r!=VK_SUBOPTIMAL_KHR)throw std::runtime_error("Vulkan error "+std::to_string(r)+". Check your display driver.");
}
struct Display{
 VkInstance instance{}; VkSurfaceKHR surface{}; VkDevice device{};
 VkQueue queue{}; VkSwapchainKHR swap{}; VkBuffer buffer{}; VkDeviceMemory memory{};
 VkCommandPool pool{}; VkCommandBuffer cmd{}; VkSemaphore ready{},complete{};
 std::vector<VkImage> images;
 VkExtent2D extent{};
 uint32_t* pixels{};
 std::string gpu;
 bool bgra=true;
 void init(HWND window){
  const char *extensions[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
  VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  ic.enabledExtensionCount=2;ic.ppEnabledExtensionNames=extensions;
  check(vkCreateInstance(&ic,nullptr,&instance));
  VkWin32SurfaceCreateInfoKHR sc{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
  sc.hwnd=window;sc.hinstance=GetModuleHandleW(nullptr);
  check(vkCreateWin32SurfaceKHR(instance,&sc,nullptr,&surface));
  uint32_t n=0;
  check(vkEnumeratePhysicalDevices(instance,&n,nullptr));
  std::vector<VkPhysicalDevice> devices(n);
  check(vkEnumeratePhysicalDevices(instance,&n,devices.data()));
  VkPhysicalDevice physical{};uint32_t family=0;
  for(auto p:devices){
   vkGetPhysicalDeviceQueueFamilyProperties(p,&n,nullptr);
   std::vector<VkQueueFamilyProperties> props(n);
   vkGetPhysicalDeviceQueueFamilyProperties(p,&n,props.data());
   for(uint32_t i=0;i<n;i++){
    VkBool32 ok=0;check(vkGetPhysicalDeviceSurfaceSupportKHR(p,i,surface,&ok));
    if(ok&&(props[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)){physical=p;family=i;break;}
   }
   if(physical)break;
  }
  if(!physical)throw std::runtime_error("No Vulkan presentation device");
  VkPhysicalDeviceProperties prop;vkGetPhysicalDeviceProperties(physical,&prop);gpu=prop.deviceName;
  float priority=1;
  VkDeviceQueueCreateInfo qc{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
  qc.queueFamilyIndex=family;qc.queueCount=1;qc.pQueuePriorities=&priority;
  const char* ext=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
  VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
  dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&qc;dc.enabledExtensionCount=1;dc.ppEnabledExtensionNames=&ext;
  check(vkCreateDevice(physical,&dc,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
  VkSurfaceCapabilitiesKHR caps;check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps));
  extent=caps.currentExtent;
  if(!extent.width||!extent.height||!(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))throw std::runtime_error("Unsupported Vulkan surface");
  check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,nullptr));
  std::vector<VkSurfaceFormatKHR> formats(n);
  check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,formats.data()));
  VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  for(auto f:formats){
   if(f.format==VK_FORMAT_B8G8R8A8_UNORM||f.format==VK_FORMAT_R8G8B8A8_UNORM){
    ci.imageFormat=f.format;ci.imageColorSpace=f.colorSpace;bgra=f.format==VK_FORMAT_B8G8R8A8_UNORM;break;
   }
  }
  if(!ci.imageFormat)throw std::runtime_error("No 32-bit Vulkan surface");
  ci.surface=surface;ci.minImageCount=std::max(2u,caps.minImageCount);
  if(caps.maxImageCount)ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
  ci.imageExtent=extent;ci.imageArrayLayers=1;ci.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  ci.preTransform=caps.currentTransform;ci.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;ci.clipped=VK_TRUE;
  check(vkCreateSwapchainKHR(device,&ci,nullptr,&swap));
  check(vkGetSwapchainImagesKHR(device,swap,&n,nullptr));images.resize(n);
  check(vkGetSwapchainImagesKHR(device,swap,&n,images.data()));
  VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  bc.size=extent.width*extent.height*4;bc.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  check(vkCreateBuffer(device,&bc,nullptr,&buffer));
  VkMemoryRequirements req;vkGetBufferMemoryRequirements(device,buffer,&req);
  VkPhysicalDeviceMemoryProperties mem;vkGetPhysicalDeviceMemoryProperties(physical,&mem);
  VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ma.allocationSize=req.size;
  auto flags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  for(;ma.memoryTypeIndex<mem.memoryTypeCount;ma.memoryTypeIndex++)
   if((req.memoryTypeBits&(1u<<ma.memoryTypeIndex))&&(mem.memoryTypes[ma.memoryTypeIndex].propertyFlags&flags)==flags)break;
  if(ma.memoryTypeIndex==mem.memoryTypeCount)throw std::runtime_error("No coherent upload memory");
  check(vkAllocateMemory(device,&ma,nullptr,&memory));
  check(vkBindBufferMemory(device,buffer,memory,0));
  check(vkMapMemory(device,memory,0,bc.size,0,(void**)&pixels));
  VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};pc.queueFamilyIndex=family;pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  check(vkCreateCommandPool(device,&pc,nullptr,&pool));
  VkCommandBufferAllocateInfo ac{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ac.commandPool=pool;ac.commandBufferCount=1;
  check(vkAllocateCommandBuffers(device,&ac,&cmd));
  VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
  check(vkCreateSemaphore(device,&sem,nullptr,&ready));check(vkCreateSemaphore(device,&sem,nullptr,&complete));
 }
 void present(){
  uint32_t index;check(vkAcquireNextImageKHR(device,swap,UINT64_MAX,ready,VK_NULL_HANDLE,&index));
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  check(vkBeginCommandBuffer(cmd,&begin));
  VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  bar.image=images[index];bar.srcQueueFamilyIndex=bar.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
  bar.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
  bar.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;bar.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&bar);
  VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={extent.width,extent.height,1};
  vkCmdCopyBufferToImage(cmd,buffer,bar.image,bar.newLayout,1,&copy);
  bar.oldLayout=bar.newLayout;bar.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  bar.srcAccessMask=bar.dstAccessMask;bar.dstAccessMask=0;
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,0,nullptr,1,&bar);
  check(vkEndCommandBuffer(cmd));
  VkPipelineStageFlags stage=VK_PIPELINE_STAGE_TRANSFER_BIT;
  VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};s.waitSemaphoreCount=1;s.pWaitSemaphores=&ready;s.pWaitDstStageMask=&stage;
  s.commandBufferCount=1;s.pCommandBuffers=&cmd;s.signalSemaphoreCount=1;s.pSignalSemaphores=&complete;
  check(vkQueueSubmit(queue,1,&s,VK_NULL_HANDLE));
  VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};p.waitSemaphoreCount=1;p.pWaitSemaphores=&complete;
  p.swapchainCount=1;p.pSwapchains=&swap;p.pImageIndices=&index;
  check(vkQueuePresentKHR(queue,&p));check(vkQueueWaitIdle(queue));
 }
 ~Display(){
  if(device){
   vkDeviceWaitIdle(device);vkDestroySemaphore(device,complete,nullptr);vkDestroySemaphore(device,ready,nullptr);
   vkDestroyCommandPool(device,pool,nullptr);if(pixels)vkUnmapMemory(device,memory);
   vkDestroyBuffer(device,buffer,nullptr);vkFreeMemory(device,memory,nullptr);
   vkDestroySwapchainKHR(device,swap,nullptr);vkDestroyDevice(device,nullptr);
  }
  if(surface)vkDestroySurfaceKHR(instance,surface,nullptr);
  if(instance)vkDestroyInstance(instance,nullptr);
 }
};
