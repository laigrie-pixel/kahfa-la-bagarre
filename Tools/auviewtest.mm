// Diagnostic CI : instancie l'Audio Unit La Bagarre comme le ferait Logic
// et tente de créer son interface Cocoa. Affiche ce qui échoue.
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#include <vector>
#include <cstdint>

int main()
{
    setvbuf (stdout, nullptr, _IONBF, 0);
    @autoreleasepool
    {
        [NSApplication sharedApplication];
        AudioComponentDescription d = { kAudioUnitType_Effect, 'LbGr', 'Dahu', 0, 0 };
        AudioComponent comp = AudioComponentFindNext (nullptr, &d);
        if (comp == nullptr) { printf ("ERREUR : composant introuvable\n"); return 1; }

        AudioUnit au = nullptr;
        OSStatus err = AudioComponentInstanceNew (comp, &au);
        printf ("InstanceNew : %d\n", (int) err);
        if (err != noErr) return 1;
        err = AudioUnitInitialize (au);
        printf ("Initialize : %d\n", (int) err);

        UInt32 size = 0; Boolean writable = false;
        err = AudioUnitGetPropertyInfo (au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &size, &writable);
        printf ("CocoaUI info : %d, taille %u\n", (int) err, size);
        if (err != noErr || size == 0) return 1;

        std::vector<uint8_t> buf (size);
        auto* info = (AudioUnitCocoaViewInfo*) buf.data();
        err = AudioUnitGetProperty (au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, info, &size);
        printf ("CocoaUI : %d\n", (int) err);
        NSURL* url = (__bridge NSURL*) info->mCocoaAUViewBundleLocation;
        NSString* cls = (__bridge NSString*) info->mCocoaAUViewClass[0];
        printf ("Bundle : %s\nClasse : %s\n", url.path.UTF8String, cls.UTF8String);

        NSBundle* bundle = [NSBundle bundleWithURL: url];
        NSError* loadErr = nil;
        BOOL loaded = [bundle loadAndReturnError: &loadErr];
        printf ("Bundle chargé : %d %s\n", loaded, loadErr ? loadErr.description.UTF8String : "");
        Class viewClass = [bundle classNamed: cls];
        printf ("Classe trouvée : %s\n", viewClass ? "oui" : "NON");
        if (viewClass == nil) return 2;

        NSObject<AUCocoaUIBase>* factory = [[viewClass alloc] init];
        printf ("Protocole AUCocoaUIBase : %s\n", [factory conformsToProtocol: @protocol (AUCocoaUIBase)] ? "oui" : "NON");
        NSView* view = nil;
        @try
        {
            view = [factory uiViewForAudioUnit: au withSize: NSMakeSize (0, 0)];
        }
        @catch (NSException* e)
        {
            printf ("EXCEPTION : %s\n", e.reason.UTF8String);
            return 3;
        }
        printf ("Vue : %s, taille %.0f x %.0f, sous-vues %lu\n", view ? "oui" : "NON",
                view.frame.size.width, view.frame.size.height, (unsigned long) view.subviews.count);
        return view ? 0 : 4;
    }
}
