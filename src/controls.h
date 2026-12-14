#pragma once
#include "render.h"
namespace t25 {
struct Controls {
    enum {Fire,Jump,Zap,Effect,Pause,Center,Stick,Aim,Count};
    bool pressed[Count]{},changed[Count]{};
    float x=0,y=0;
    Ray ray{};
    HandSamples samples;
#ifdef FRAME_XR
    XrActionSet set=XR_NULL_HANDLE;
    XrAction actions[Count]{};
    XrSpace aimSpace=XR_NULL_HANDLE;
    bool attached=false,reported=false;
    void init(vr_xr_t& xr){
        const char* names[]={"fire","jump","zap","preset","pause","recenter","steer","aim"};
        const char* labels[]={"Fire or Confirm","Jaguar A","Jaguar C","Change Effect","Pause","Recenter","Move","Claw Pointer"};
        XrActionSetCreateInfo si{XR_TYPE_ACTION_SET_CREATE_INFO};
        std::strcpy(si.actionSetName,"game");
        std::strcpy(si.localizedActionSetName,"Game");
        if(XR_FAILED(xrCreateActionSet(xr.instance,&si,&set)))return;
        for(int i=0;i<Count;i++){
            XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
            std::strcpy(info.actionName,names[i]);
            std::strcpy(info.localizedActionName,labels[i]);
            info.actionType=i==Aim?XR_ACTION_TYPE_POSE_INPUT:i==Stick?XR_ACTION_TYPE_VECTOR2F_INPUT:XR_ACTION_TYPE_BOOLEAN_INPUT;
            if(XR_FAILED(xrCreateAction(set,&info,&actions[i])))return;
        }
        auto suggest=[&](const char* profile,std::array<const char*,Aim> paths){
            XrInteractionProfileSuggestedBinding s{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            if(XR_FAILED(xrStringToPath(xr.instance,profile,&s.interactionProfile)))return;
            XrActionSuggestedBinding bindings[Count]{};
            for(int i=0;i<Aim;i++){
                bindings[i].action=actions[i];
                auto path=std::string("/user/hand/")+paths[i];
                if(XR_FAILED(xrStringToPath(xr.instance,path.c_str(),&bindings[i].binding)))return;
            }
            bindings[Aim].action=actions[Aim];
            s.suggestedBindings=bindings;s.countSuggestedBindings=Count;
            auto result=xrStringToPath(xr.instance,"/user/hand/right/input/aim/pose",&bindings[Aim].binding);
            if(XR_SUCCEEDED(result))result=xrSuggestInteractionProfileBindings(xr.instance,&s);
            if(XR_FAILED(result)){
                s.countSuggestedBindings=Aim;
                result=xrSuggestInteractionProfileBindings(xr.instance,&s);
            }
            std::fprintf(stderr,"[t25] %s bindings %d aim=%d\n",profile,int(result),s.countSuggestedBindings==Count);
        };
        if(xr.ext_frame_controller)suggest("/interaction_profiles/valve/frame_controller_valve",{
            "right/input/a/click","right/input/x/click","right/input/b/click","right/input/y/click",
            "right/input/menu/click","left/input/view/click","left/input/thumbstick"});
        suggest("/interaction_profiles/valve/index_controller",{
            "right/input/a/click","left/input/a/click","right/input/b/click","left/input/b/click",
            "right/input/thumbstick/click","left/input/thumbstick/click","left/input/thumbstick"});
        suggest("/interaction_profiles/oculus/touch_controller",{
            "right/input/a/click","left/input/x/click","right/input/b/click","left/input/y/click",
            "right/input/thumbstick/click","left/input/thumbstick/click","left/input/thumbstick"});
        XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        attach.countActionSets=1;attach.actionSets=&set;
        attached=XR_SUCCEEDED(xrAttachSessionActionSets(xr.session,&attach));
        XrActionSpaceCreateInfo space{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        space.action=actions[Aim];space.poseInActionSpace.orientation.w=1;
        if(attached && XR_SUCCEEDED(xrCreateActionSpace(xr.session,&space,&aimSpace)))
            std::fprintf(stderr,"[t25] claw pointer ready\n");
    }
    void poll(vr_xr_t& xr,bool active,const vr_recentre_t& anchor){
        ray={};
        std::fill_n(pressed,Count,false);std::fill_n(changed,Count,false);x=y=0;
        if(!active || !attached){samples={};return;}
        XrActiveActionSet live{set,XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.activeActionSets=&live;sync.countActiveActionSets=1;
        if(xrSyncActions(xr.session,&sync)!=XR_SUCCESS){samples={};return;}
        if(!reported){
            XrPath hand;
            XrInteractionProfileState profile{XR_TYPE_INTERACTION_PROFILE_STATE};
            char name[XR_MAX_PATH_LENGTH]{};uint32_t size;
            if(XR_SUCCEEDED(xrStringToPath(xr.instance,"/user/hand/right",&hand)) &&
               XR_SUCCEEDED(xrGetCurrentInteractionProfile(xr.session,hand,&profile)) && profile.interactionProfile &&
               XR_SUCCEEDED(xrPathToString(xr.instance,profile.interactionProfile,sizeof name,&size,name))){
                std::fprintf(stderr,"[t25] active input %s\n",name);
                reported=true;
            }
        }
        XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
        for(int i=0;i<Stick;i++){
            get.action=actions[i];
            XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
            if(XR_SUCCEEDED(xrGetActionStateBoolean(xr.session,&get,&state)) && state.isActive){
                pressed[i]=state.currentState;
                changed[i]=state.changedSinceLastSync && state.currentState;
            }
        }
        get.action=actions[Stick];
        XrActionStateVector2f axis{XR_TYPE_ACTION_STATE_VECTOR2F};
        if(XR_SUCCEEDED(xrGetActionStateVector2f(xr.session,&get,&axis)) && axis.isActive){
            x=axis.currentState.x;y=axis.currentState.y;
        }
        if(!aimSpace || !xr.frame.views_valid || changed[Center]){samples={};return;}
        get.action=actions[Aim];
        XrActionStatePose pose{XR_TYPE_ACTION_STATE_POSE};
        XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
        constexpr auto bits=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                            XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
        if(XR_FAILED(xrGetActionStatePose(xr.session,&get,&pose)) || !pose.isActive ||
            XR_FAILED(xrLocateSpace(aimSpace,xr.local_space,xr.frame.predicted_display_time,&loc)) ||
            (loc.locationFlags&bits)!=bits){
            ray=samples.sample({},xr.frame.predicted_display_time);
            return;
        }
        auto p=loc.pose.position;auto q=loc.pose.orientation;
        float yaw[4],basis[9],orient[4],r[9],h[3];
        float rot[]={q.x,q.y,q.z,q.w};
        float offset[]={p.x-anchor.origin[0],p.y-anchor.origin[1],p.z-anchor.origin[2]};
        vr_quat_from_yaw(-anchor.yaw,yaw);
        vr_mat3_from_quat(yaw,basis);vr_mat3_mulv(basis,offset,h);
        vr_quat_mul(yaw,rot,orient);vr_mat3_from_quat(orient,r);
        ray=samples.sample({{h[0],h[1],h[2]},{-r[6],-r[7],-r[8]}},xr.frame.predicted_display_time);
    }
    ~Controls(){
        if(aimSpace)xrDestroySpace(aimSpace);
        if(set)xrDestroyActionSet(set);
    }
#endif
};
}
